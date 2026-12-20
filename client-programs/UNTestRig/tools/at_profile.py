#!/usr/bin/env python3
"""Capture exact AT replies and UART observation timestamps on UNTestRig 23+."""
import argparse,collections,http.client,json,os,statistics,struct,time,zlib
from pathlib import Path
from rigctl import RigClient
DEFAULT=['AT','AT+SLEEP?','AT+UART_CUR?','AT+CIPMUX?','AT+CIPRECVMODE?','AT+GMR','AT+UNTESTINVALID','AT+PING="192.168.0.1"']

def spread(values):
    v=sorted(values)
    if not v:return None
    return dict(min=min(v),max=max(v),jitter=max(v)-min(v),median=statistics.median(v),p95=v[min(len(v)-1,int(.95*len(v)))])

def decode(header,times):
    if len(header)!=512 or header[:8] not in (b'UNATREC1',b'UNATREC2'):raise ValueError('missing capture header')
    length=header[10];got=struct.unpack_from('<H',header,14)[0]
    if length>64 or got>400:raise ValueError('invalid trace bounds')
    if header[:8]==b'UNATREC2' and got>64:raise ValueError('invalid workspace trace length')
    cpu,=struct.unpack_from('<I',header,32);baud,=struct.unpack_from('<I',header,20)
    if not cpu or not baud:raise ValueError('invalid clock or baud metadata')
    scale=8_000_000/cpu
    txend,elapsed=struct.unpack_from('<II',header,24)
    command=header[48:48+length];raw=header[112:112+got]
    txcount=struct.unpack_from('<H',header,16)[0] if header[:8]==b'UNATREC2' else length
    if not 1<=txcount<=length:raise ValueError('invalid TX observation count')
    tx=list(struct.unpack_from('<'+'I'*txcount,times))
    rx=list(struct.unpack_from('<'+'I'*got,times,256))
    if any(b<=a for a,b in zip(rx,rx[1:])) or any(t>elapsed for t in rx+tx):
        raise ValueError('invalid or nonmonotonic capture timestamps')
    echo=len(command) if header[9] and raw.startswith(command) else 0
    gaps=[(b-a)*scale for a,b in zip(rx,rx[1:])]
    reply=dict(command=command.decode('ascii'),sleep=header[8],echo=header[9],flags=header[11],
        baud=baud,
        capture_backend='spi_ram' if header[:8]==b'UNATREC1' else 'avr_workspace',
        tx_observation_count=txcount,
        sample=struct.unpack_from('<H',header,12)[0],token=header[44:48].hex(),
        rx_hex=raw.hex(),rx_ascii=raw.decode('ascii','backslashreplace'),
        tx_udr_write_ticks=tx,rx_ticks=rx,clock_hz=cpu,timer_divisor=8,
        tx_complete_ticks=txend,capture_end_ticks=elapsed,
        first_rx_us=(rx[0]-txend)*scale if rx else None,
        first_reply_us=(rx[echo]-txend)*scale if len(rx)>echo else None,
        completion_us=(rx[-1]-txend)*scale if rx else None,
        interbyte_us=gaps,echo_prefix_matched=not header[9] or bool(echo))
    # EspUartReopen uses U2X and integer-rounded UBRR. This prediction assumes
    # contiguous 8N1 frames; keep it separate from observed TXC and RXC times.
    divider=(cpu+4*baud)//(8*baud)
    if not divider:raise ValueError('invalid AVR baud divider')
    observed=(txend-tx[0])*scale
    predicted=len(command)*10*8*divider*1e6/cpu
    reply.update(avr_ubrr=divider-1,avr_actual_baud=cpu/(8*divider),
        tx_observed_span_us=observed,tx_predicted_contiguous_us=predicted,
        tx_span_error_us=observed-predicted,
        first_rx_from_first_tx_us=(rx[0]-tx[0])*scale if rx else None)
    return reply

def summary(rows):
    valid=[r for r in rows if not r['flags']]
    variants=collections.Counter(r['rx_hex'] for r in rows)
    return dict(samples=len(rows),valid_samples=len(valid),
        first_reply_us=spread([r['first_reply_us'] for r in valid if r['first_reply_us'] is not None]),
        completion_us=spread([r['completion_us'] for r in valid if r['completion_us'] is not None]),
        interbyte_us=spread([g for r in valid for g in r['interbyte_us']]),
        tx_observed_span_us=spread([r['tx_observed_span_us'] for r in valid]),
        tx_span_error_us=spread([r['tx_span_error_us'] for r in valid]),
        reply_variants=[dict(hex=h,text=bytes.fromhex(h).decode('ascii','backslashreplace'),count=n) for h,n in variants.items()])

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('host');p.add_argument('--output',type=Path,required=True)
    p.add_argument('--samples',type=int,default=32);p.add_argument('--idle-ms',type=int,default=100)
    p.add_argument('--command',action='append');p.add_argument('--sleep',type=int,nargs='+',default=[0,1],choices=[0,1,3])
    p.add_argument('--echo',type=int,choices=[0,1],default=0)
    p.add_argument('--baud',type=int,choices=[9600,57600,115200,223722,230400],default=115200)
    a=p.parse_args()
    if not 1<=a.samples<=64 or not 0<=a.idle_ms<=2000:p.error('invalid samples or idle interval')
    a.output.mkdir(parents=True,exist_ok=True);client=RigClient(a.host)
    records=[];result=dict(host=a.host,samples_per_case=a.samples,echo=a.echo,baud=a.baud,
        requested_idle_min_ms=a.idle_ms,quiet_ms=20,timeout_ms=5000,
        timing_reference='AVR UART register observations; TXC anchor, polled RXC, IRQs off. SPI backend writes RAM during capture; workspace backend retains AVR SRAM. SD writes occur afterward. TX wire prediction assumes contiguous U2X 8N1 frames.',
        modes='0=no sleep, 1=DTIM modem sleep, 3=listen-interval modem sleep; CPU light sleep is not measured',cases=[])
    def call(method,path,body=None,headers=None):
        for retry in range(8):
            try:return client.request(method,path,body,headers,timeout=15)
            except (OSError,http.client.HTTPException,ValueError):
                if retry==7:raise
                time.sleep(2)
    def sector(index):
        for retry in range(8):
            try:
                time.sleep(max(0,client.next_request-time.monotonic()))
                c=http.client.HTTPConnection(client.endpoint.hostname,client.endpoint.port or 8080,timeout=15)
                try:
                    c.request('GET',f'/v1/capture/{index}');r=c.getresponse();data=r.read(513)
                    if r.status!=200 or len(data)!=512:raise ValueError(f'capture sector {index}: status={r.status}, bytes={len(data)}')
                    return data
                finally:c.close();client.next_request=time.monotonic()+.1
            except (OSError,http.client.HTTPException,ValueError):
                if retry==7:raise
                time.sleep(2)
    try:
        for mode in a.sleep:
            for cmd_index,command in enumerate(a.command or DEFAULT):
                wire=(command+'\r\n').encode('ascii')
                if not 4<=len(wire)<=64 or '\r' in command or '\n' in command:p.error('invalid command')
                before=call('GET','/v1/status')
                if before['build']<23:raise RuntimeError('requires UNTestRig build 23')
                if before['build']<24 and (a.baud!=115200 or command.startswith('AT+CIPSTART=')):
                    raise RuntimeError('baud/connection capture requires UNTestRig build 24')
                plan=bytearray(b'\xff'*512);plan[:8]=b'UNATPL01'
                plan[8:11]=bytes([mode,a.echo,len(wire)])
                struct.pack_into('<HHHH',plan,12,a.samples,a.idle_ms,20,5000)
                struct.pack_into('<I',plan,20,a.baud)
                token=os.urandom(4);plan[44:48]=token;plan[48:48+len(wire)]=wire
                crc=zlib.crc32(plan)
                call('POST','/v1/firmware/begin',struct.pack('<III',512,0,crc))
                call('POST','/v1/firmware/chunk',plan,{'X-Image-CRC32':f'{crc:08x}','X-Flash-Offset':'0'})
                # Discard flash eligibility, retaining the inert plan bytes.
                call('POST','/v1/firmware/discard',b'')
                call('POST','/v1/tests/at',b'');job=client.wait(before['run'],360)
                result['last_job']=job
                rows=[];count=min(a.samples,job['samples']+(not job['passed']))
                for i in range(count):
                    h=sector(i*5)
                    if h[44:48]!=token:
                        if not job['passed'] and not job['samples']:
                            raise RuntimeError('capture did not start; baud or setup verification failed')
                        raise ValueError('stale capture token')
                    got=struct.unpack_from('<H',h,14)[0]
                    parts=(256+got*4+511)//512
                    t=b''.join(sector(i*5+j+1) for j in range(parts))
                    row=decode(h,t);rows.append(row);records.append(row)
                    (a.output/f'mode{mode}-cmd{cmd_index}-sample{i}.bin').write_bytes(h+t)
                case=dict(command=command,sleep=mode,echo=a.echo,baud=a.baud,job=job,summary=summary(rows))
                result['cases'].append(case)
                print(json.dumps(dict(command=command,sleep=mode,**case['summary'])),flush=True)
                (a.output/'results.json').write_text(json.dumps(result,indent=2)+'\n')
                (a.output/'traces.json').write_text(json.dumps(records,indent=2)+'\n')
                if not job['passed']:raise RuntimeError('capture flagged errors; recorded traces retained')
    except Exception as error:
        result['error']=str(error);(a.output/'results.json').write_text(json.dumps(result,indent=2)+'\n')
        raise
if __name__=='__main__':main()
