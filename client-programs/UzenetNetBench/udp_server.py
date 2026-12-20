"""Same binary integrity protocol over fixed-peer ESP-AT UDP passthrough."""
from pathlib import Path
import argparse,json,signal,socket,time
import protocol as nb
from server import phase

def serve(args):
    args.output.mkdir(parents=True,exist_ok=False);results=[];hello=None;error=None
    with(args.output/'events.jsonl').open('x')as log:
        def emit(row):log.write(json.dumps(row)+'\n');log.flush();print(json.dumps(row),flush=True)
        with socket.socket(socket.AF_INET,socket.SOCK_DGRAM)as sock:
            if getattr(args,'no_udp_checksum',False):sock.setsockopt(socket.SOL_SOCKET,getattr(socket,'SO_NO_CHECK',11),1)
            sock.bind((args.bind,args.port));sock.settimeout(args.accept_timeout)
            ready=dict(event='listening',time=time.time(),bind=args.bind,port=sock.getsockname()[1],udp=True,UDP_checksum_enabled=not getattr(args,'no_udp_checksum',False))
            partial=args.output/'ready.json.tmp';partial.write_text(json.dumps(ready,indent=2)+'\n');partial.replace(args.output/'ready.json');emit(ready)
            try:
                packet,address=sock.recvfrom(4096);hello=nb.hello(packet)
                if not hello['udp']or hello['tls']:raise nb.ProtocolError('UDP listener requires UDP HELLO')
                sock.connect(address);emit(dict(event='hello',time=time.time(),peer=address,hello=hello))
                if args.settle_seconds:time.sleep(args.settle_seconds)
                rate=args.download_rate
                plan=dict(name='UDP-download-'+str(rate),seconds=args.seconds,
                    down_blocks=max(1,int(rate*args.seconds/nb.FRAME)),up_blocks=0,down_wire_rate=rate,up_wire_rate=0,send_group=1)
                measured=phase(sock,hello,1,plan,emit);results.append(measured)
                if measured['integrity_passed']:sock.sendall(nb.command(2,0,0,0,0,1000,0))
            except Exception as exc:
                error=dict(type=type(exc).__name__,message=str(exc));emit(dict(event='error',time=time.time(),error=error))
        report=dict(time=time.time(),passed=bool(results)and all(r['passed']for r in results)and error is None,
            UDP_checksum_enabled=not getattr(args,'no_udp_checksum',False),
            hello=hello,phases=results,error=error,scope='Local UDP comparison: same ESP firmware, UART speed, frame size and rate; no TCP/TLS/Room.')
        (args.output/'result.json').write_text(json.dumps(report,indent=2)+'\n');emit(dict(event='finished',time=time.time(),passed=report['passed']))
    return report

if __name__=='__main__':
    def stopped(signum,frame):raise InterruptedError('UDP listener stopped by controller')
    signal.signal(signal.SIGTERM,stopped);signal.signal(signal.SIGINT,stopped)
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--bind',required=True);p.add_argument('--port',type=int,default=18081)
    p.add_argument('--output',type=Path,required=True);p.add_argument('--seconds',type=float,default=30)
    p.add_argument('--download-rate',type=int,default=24000);p.add_argument('--accept-timeout',type=float,default=360)
    p.add_argument('--settle-seconds',type=float,default=0)
    p.add_argument('--no-udp-checksum',action='store_true',help='Diagnostic IPv4 UDP checksum comparison; application CRC32 remains mandatory')
    a=p.parse_args();assert 0<a.seconds<=60 and 1000<=a.download_rate<=44744 and 0<=a.settle_seconds<=25
    raise SystemExit(0 if serve(a)['passed']else 1)
