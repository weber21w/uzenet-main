"""One local PC listener; byte integrity and receiver-confirmed throughput."""
from pathlib import Path
import argparse,json,math,select,signal,socket,ssl,struct,time
import protocol as nb

def tcp_outq(sock):
    """Linux SIOCOUTQ: queued TCP bytes not cumulatively acknowledged.

    Includes bytes not yet transmitted. Unlike SIOCOUTQNSD, this bounds both
    the local backlog and bytes the ESP may still hold out of order.
    """
    import fcntl,termios
    return struct.unpack('i',fcntl.ioctl(sock,termios.TIOCOUTQ,struct.pack('i',0)))[0]

def tcp_info(sock):
    """Linux TCP_INFO fields needed to see loss without a packet capture."""
    raw=sock.getsockopt(socket.IPPROTO_TCP,socket.TCP_INFO,104)
    if len(raw)<104:return None
    word=lambda n:struct.unpack_from('=I',raw,8+4*n)[0]
    return dict(rto_us=word(0),unacked=word(4),rtt_us=word(15),cwnd=word(18),total_retrans=word(23))

def receive_exact(sock,length,timeout):
    end=time.monotonic()+timeout;data=bytearray()
    while len(data)<length:
        left=end-time.monotonic()
        if left<=0:raise TimeoutError('Timed out waiting for protocol record')
        if not (hasattr(sock,'pending')and sock.pending())and not select.select([sock],[],[],min(left,.2))[0]:continue
        try:part=sock.recv(length-len(data))
        except (BlockingIOError,ssl.SSLWantReadError):continue
        if not part:raise ConnectionError('Peer closed before complete protocol record')
        data.extend(part)
    return bytes(data)

def phase(sock,hello,number,plan,emit,tx_status=None):
    down,up=plan['down_blocks'],plan['up_blocks'];rate=plan['down_wire_rate'];txrate=plan['up_wire_rate']
    mode=nb.DUPLEX if down and up else nb.DOWN if down else nb.UP
    seed=(0x12345678+number*0x1020304)&0xffffffff
    timeout_ms=plan.get('timeout_ms',min(480000,int((plan['seconds']*2+30)*1000)))
    # Build segmented phases first: frame edges must not cut segments short, and
    # generating the pattern must not delay the stream once the AVR is timing it.
    prebuilt=b''.join(nb.frame(number,n,seed,nb.DOWN)for n in range(down))if plan.get('segment_bytes')else b''
    sock.settimeout(10);sock.sendall(nb.command(number,mode,down,up,txrate,timeout_ms,seed))
    nb.ready(receive_exact(sock,12,plan.get('ready_timeout',10)),number,mode)
    queue_limit=plan.get('max_outstanding_bytes',0)
    if queue_limit and (hello['tls'] or hello.get('udp')):
        raise ValueError('Outstanding-byte comparison requires plain TCP')
    if queue_limit and queue_limit<plan.get('send_group',1)*nb.FRAME:
        raise ValueError('Outstanding-byte limit must fit one send group')
    peak_queued=0;chunk=plan.get('segment_bytes',0);peak_unacked=0
    info_before=None if hello['tls']or hello.get('udp')else tcp_info(sock);gap_report=None
    sock.setblocking(False)
    begin=time.monotonic();deadline=begin+timeout_ms/1000+10;next_send=begin
    data=prebuilt;group=down if prebuilt else 0;position=sent_blocks=sent_bytes=got_blocks=0;incoming=bytearray();record=None
    burst_sent=burst_bytes=0;burst_begin=begin
    last_receive=begin;max_upload_gap=0
    emit(dict(event='phase-start',time=time.time(),number=number,plan=plan))
    while record is None or(hello.get('gap_report')and gap_report is None):
        if tx_status:tx_status.drain()
        now=time.monotonic()
        if now>=deadline:raise TimeoutError('Phase exceeded its deadline')
        writing=sent_blocks<down and now>=next_send
        wait=min(.05,max(0,next_send-now))if sent_blocks<down and not writing else .05
        if queue_limit:
            queued=tcp_outq(sock);peak_queued=max(peak_queued,queued)
            need=len(data)-position if data else min(plan.get('send_group',1),down-sent_blocks)*nb.FRAME
            if writing and queued+need>queue_limit:
                writing=False;wait=.001
        reads,writes,_=select.select([sock],[sock]if writing else [],[],wait)
        if hasattr(sock,'pending')and sock.pending():reads=[sock]
        if reads:
            try:part=sock.recv(65536)
            except (BlockingIOError,ssl.SSLWantReadError,ssl.SSLWantWriteError):part=None
            if part==b'':raise ConnectionError('Peer disconnected during phase '+str(number))
            if part:
                clock=time.monotonic();max_upload_gap=max(max_upload_gap,clock-last_receive);last_receive=clock;incoming.extend(part)
                while len(incoming)>=4:
                    magic=bytes(incoming[:4]);length={b'UZU1':nb.FRAME,b'UZR1':nb.RESULT,b'UZG1':nb.GAPS}.get(magic,0)
                    if record is not None and magic!=b'UZG1':length=0
                    if not length:raise nb.ProtocolError('Unexpected AVR record prefix')
                    if len(incoming)<length:break
                    packet=bytes(incoming[:length]);del incoming[:length]
                    if magic==b'UZU1':
                        nb.verify_frame(packet,number,got_blocks,seed,nb.UP);got_blocks+=1
                    elif magic==b'UZR1':record=nb.result(packet)
                    elif record is None:raise nb.ProtocolError('Gap report arrived before its result')
                    else:gap_report=nb.gaps(packet,number);break
        if writes:
            if chunk and not burst_sent:burst_begin=now
            if not data:
                group=min(plan.get('send_group',1),down-sent_blocks)
                data=b''.join(nb.frame(number,sent_blocks+i,seed,nb.DOWN)for i in range(group));position=0
            # MSG_EOR keeps Linux from merging deliberately small segments.
            try:n=sock.send(data[position:position+chunk],socket.MSG_EOR)if chunk else sock.send(data[position:])
            except (BlockingIOError,ssl.SSLWantWriteError,ssl.SSLWantReadError):n=0
            if n:
                position+=n;sent_bytes+=n
                if queue_limit:
                    queued=tcp_outq(sock);peak_queued=max(peak_queued,queued)
                    if queued>queue_limit:raise RuntimeError('Outstanding-byte comparison exceeded its limit')
                if chunk:
                    peak_unacked=max(peak_unacked,tcp_info(sock)['unacked'])
                    burst_sent+=1
                    # Hold the whole burst's time budget until its last segment.
                    burst_bytes+=n
                    if burst_sent>=plan['burst_segments']:
                        next_send=max(next_send,burst_begin)+burst_bytes/rate;burst_sent=burst_bytes=0
                elif rate:next_send=max(next_send,time.monotonic())+n/rate
                if position==len(data):sent_blocks+=group;data=b''
    if tx_status:tx_status.drain()
    if incoming:raise nb.ProtocolError('Unexpected trailing bytes after result')
    end=time.monotonic();sock.settimeout(10)
    clock=hello['clock_hz']/64;elapsed=record['elapsed_ticks']/clock
    valid=record['phase']==number and record['mode']==mode and record['status']==0 and not any(record[k]for k in
        ('uart_fault_bits','crc_errors','pattern_errors','sequence_errors','malformed','rx_fault_count'))
    valid=valid and sent_blocks==down and got_blocks==up and record['down_blocks']==down and record['up_blocks']==up
    valid=valid and record['down_bytes']==down*nb.PAYLOAD and record['up_bytes']==up*nb.PAYLOAD
    verified_down=record['down_blocks'];verified_up=min(got_blocks,record['up_blocks'])
    down_rate=verified_down*nb.FRAME/elapsed if down and elapsed else None
    up_rate=verified_up*nb.FRAME/elapsed if up and elapsed else None
    max_gap=record['max_rx_gap_ticks']/clock if down else None
    # Duplex ends when both directions finish; independent rates are lower
    # bounds over that common interval. Exact bytes and gaps are still checked.
    rate_ok=True
    if down and not up:rate_ok=down_rate>=.94*rate if rate else down_rate>=min(26000,hello['baud']/10*.9)
    if up and not down:rate_ok=up_rate>=.94*txrate if txrate else up_rate>=min(26000,hello['baud']/10*.9)
    output=dict(event='phase-result',time=time.time(),number=number,plan=plan,avr=record,integrity_passed=bool(valid),
                passed=bool(valid and rate_ok and (max_gap is None or max_gap<=.5)),
                receiver_elapsed_s=elapsed,pc_elapsed_s=end-begin,download_wire_bytes_s=down_rate,upload_wire_bytes_s=up_rate,
                download_payload_bytes_s=verified_down*nb.PAYLOAD/elapsed if down and elapsed else None,
                upload_payload_bytes_s=verified_up*nb.PAYLOAD/elapsed if up and elapsed else None,
                max_avr_rx_gap_s=max_gap,max_avr_poll_gap_us=record['max_poll_gap_ticks']/clock*1e6,
                max_pc_upload_receive_gap_s=max_upload_gap if up else None,pc_download_wire_bytes=sent_bytes,pc_verified_upload_blocks=got_blocks)
    if gap_report:output['avr_gaps']=gap_report
    if info_before:
        after=tcp_info(sock);output['tcp']=dict(after,retransmitted_segments=after['total_retrans']-info_before['total_retrans'])
    if chunk:output['tcp']['peak_unacked_segments']=peak_unacked
    if queue_limit:output['max_observed_outstanding_bytes']=peak_queued
    emit(output)
    return output

def plans(seconds,soak_seconds,baud):
    if baud<200000:rates=(6000,9000,0);soak_rate=8000;duplex_down,duplex_up=6000,4000
    else:rates=(24000,32000,40000,0);soak_rate=28000;duplex_down,duplex_up=28000,16000
    def item(name,down_rate,up_rate,duration,download=True,upload=False):
        down=max(1,int((down_rate or baud/10)*duration/nb.FRAME))if download else 0
        up=max(1,int((up_rate or baud/10)*duration/nb.FRAME))if upload else 0
        return dict(name=name,seconds=duration,down_blocks=down,up_blocks=up,down_wire_rate=down_rate,up_wire_rate=up_rate)
    out=[item('download-'+str(rates[0]),rates[0],0,seconds),item('download-soak',soak_rate,0,soak_seconds)]
    out.extend(item('download-'+str(r),r,0,seconds)for r in rates[1:])
    out.append(item('upload-unpaced',0,0,seconds,False,True))
    out.append(item('duplex',duplex_down,duplex_up,2*seconds,True,True))
    assert sum(p['seconds']for p in out)<=450,'Matrix exceeds diagnostic runtime budget'
    assert all(max(p['down_blocks'],p['up_blocks'])<=16384 for p in out)
    return out

def burst_plans(seconds,rate):
    """Same bytes/s throughout. Only packet size and burst length change.

    Each burst fits the ESP's 5760-byte window. If byte rate or radio time were
    the limit, 4x1440 and 36x144 bursts should behave alike. If the number of
    waiting packets is the limit (the lwIP socket mailbox holds six), only the
    many-packet bursts should stall. Forward then reversed order exposes drift.
    """
    cases=[(1440,1),(1440,4),(528,1),(528,6),(528,10),(144,1),(144,6),(144,36)]
    out=[]
    for size,burst in cases+cases[::-1]:
        out.append(dict(name=f'{burst}x{size}',seconds=seconds,down_blocks=max(1,int(rate*seconds/nb.FRAME)),up_blocks=0,
            down_wire_rate=rate,up_wire_rate=0,segment_bytes=size,burst_segments=burst))
    return out

def serve(args):
    args.output.mkdir(parents=True,exist_ok=False);events=args.output/'events.jsonl';results=[];hello=None
    with events.open('x')as log:
        def emit(row):log.write(json.dumps(row)+'\n');log.flush();print(json.dumps(row),flush=True)
        listener=socket.socket();listener.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1)
        if getattr(args,'mss',None):listener.setsockopt(socket.IPPROTO_TCP,socket.TCP_MAXSEG,args.mss)
        listener.bind((args.bind,args.port));listener.listen(1);listener.settimeout(args.accept_timeout)
        ready=dict(event='listening',time=time.time(),bind=args.bind,port=listener.getsockname()[1],tls=bool(args.cert))
        # Publish atomically: callers poll for this file and read it at once.
        partial=args.output/'ready.json.tmp';partial.write_text(json.dumps(ready,indent=2)+'\n');partial.replace(args.output/'ready.json');emit(ready)
        context=None
        if args.cert and not getattr(args,'client_certificate',False):
            context=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER);context.minimum_version=context.maximum_version=ssl.TLSVersion.TLSv1_2
            context.load_cert_chain(args.cert,args.key)
        error=None;tx_status=None
        try:
            sock,address=listener.accept();sock.settimeout(30);sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
            emit(dict(event='accepted',time=time.time(),peer=address,negotiated_mss=sock.getsockopt(socket.IPPROTO_TCP,socket.TCP_MAXSEG)))
            with sock:
                if getattr(args,'wifi_tx_status',False):
                    if args.cert:raise ValueError('Wi-Fi TX status requires plain TCP')
                    from wifi_status import WifiTxStatus
                    tx_status=WifiTxStatus(sock,args.output/'wifi-tx-status.jsonl')
                    emit(dict(event='wifi-tx-status-enabled',instrumented_TX_path=True))
                if getattr(args,'client_certificate',False):
                    from tls_transport import Transport
                    sock=Transport(sock,args.cert,args.key)
                    emit(dict(event='tls-handshake',time=time.time(),**sock.metadata))
                elif context:sock=context.wrap_socket(sock,server_side=True)
                with sock:
                    hello=nb.hello(receive_exact(sock,nb.HELLO,10));emit(dict(event='hello',time=time.time(),hello=hello))
                    if hello['tls']!=bool(args.cert):raise nb.ProtocolError('AVR/PC transport mismatch')
                    if hello['udp']:raise nb.ProtocolError('UDP HELLO received on TCP listener')
                    settle=getattr(args,'settle_seconds',0)
                    if settle:emit(dict(event='settling',time=time.time(),seconds=settle));time.sleep(settle)
                    matrix=plans(args.seconds,args.soak_seconds,hello['baud'])
                    if getattr(args,'download_rate',None):
                        rate=args.download_rate
                        matrix=[dict(name='download-'+str(rate),seconds=args.seconds,
                            down_blocks=max(1,int(rate*args.seconds/nb.FRAME)),up_blocks=0,
                            down_wire_rate=rate,up_wire_rate=0)]
                    if getattr(args,'upload_rate',None):
                        rate=args.upload_rate
                        matrix=[dict(name='upload-'+str(rate),seconds=args.seconds,
                            down_blocks=0,up_blocks=max(1,int(rate*args.seconds/nb.FRAME)),
                            down_wire_rate=0,up_wire_rate=rate)]
                    if getattr(args,'burst_matrix',None):
                        if args.cert:raise ValueError('Burst matrix requires plain TCP')
                        matrix=burst_plans(args.seconds,args.burst_matrix)
                    for plan in matrix:plan['send_group']=getattr(args,'record_frames',None)or(2 if args.cert else 1)
                    queue_limit=getattr(args,'max_outstanding_bytes',None)
                    if queue_limit:
                        if args.cert:raise ValueError('Outstanding-byte comparison requires plain TCP')
                        for plan in matrix:plan['max_outstanding_bytes']=queue_limit
                    if getattr(args,'ready_timeout',None)is not None:
                        for plan in matrix:plan['ready_timeout']=args.ready_timeout
                    for n,plan in enumerate(matrix,1):
                        measured=phase(sock,hello,n,plan,emit,tx_status);results.append(measured)
                        if not measured['integrity_passed']:raise nb.ProtocolError('AVR phase failed integrity or byte-count checks')
                    sock.sendall(nb.command(len(matrix)+1,0,0,0,0,1000,0))
        except Exception as exc:
            error=dict(type=type(exc).__name__,message=str(exc));emit(dict(event='error',time=time.time(),error=error))
        finally:
            if tx_status:tx_status.close()
            listener.close()
        report=dict(time=time.time(),passed=bool(results)and all(r['passed']for r in results)and error is None,
                    hello=hello,phases=results,error=error,scope='Local PC endpoint, installed ESP firmware, headless buffered AVR; no Room/Radio/cloud route.')
        (args.output/'result.json').write_text(json.dumps(report,indent=2)+'\n');emit(dict(event='finished',time=time.time(),passed=report['passed']))
    return report

if __name__=='__main__':
    def stopped(signum,frame):raise InterruptedError('Local bench listener stopped by controller')
    signal.signal(signal.SIGTERM,stopped);signal.signal(signal.SIGINT,stopped)
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--bind',required=True);p.add_argument('--port',type=int,default=18081)
    p.add_argument('--output',type=Path,required=True);p.add_argument('--seconds',type=float,default=30);p.add_argument('--soak-seconds',type=float,default=120)
    p.add_argument('--ready-timeout',type=float,help='Diagnostic-only initial READY deadline; default10s')
    p.add_argument('--accept-timeout',type=float,default=240);p.add_argument('--cert');p.add_argument('--key')
    p.add_argument('--client-certificate',action='store_true');p.add_argument('--record-frames',type=int,choices=(1,2,3))
    p.add_argument('--download-rate',type=int);p.add_argument('--mss',type=int)
    p.add_argument('--upload-rate',type=int);p.add_argument('--settle-seconds',type=float,default=0)
    p.add_argument('--burst-matrix',type=int,metavar='RATE',help='Plain TCP: fixed byte rate, varied packet size and burst length')
    p.add_argument('--wifi-tx-status',action='store_true',help='Linux plain TCP: request PC-to-AP Wi-Fi ACK reports; changes TX path')
    p.add_argument('--max-outstanding-bytes',type=int,help='Linux plain-TCP diagnostic: bound queued plus unacknowledged bytes')
    args=p.parse_args();assert 0<args.seconds<=60 and 0<args.soak_seconds<=240 and bool(args.cert)==bool(args.key)
    assert not args.client_certificate or args.cert
    assert args.download_rate is None or 1000<=args.download_rate<=44744
    assert args.burst_matrix is None or(1000<=args.burst_matrix<=44744 and args.seconds<=20 and not args.download_rate and not args.upload_rate)
    assert args.mss is None or 256<=args.mss<=1460
    assert args.upload_rate is None or 1000<=args.upload_rate<=44744
    assert not(args.download_rate and args.upload_rate)and 0<=args.settle_seconds<=25
    assert args.max_outstanding_bytes is None or nb.FRAME<=args.max_outstanding_bytes<=65536
    raise SystemExit(0 if serve(args)['passed']else 1)
