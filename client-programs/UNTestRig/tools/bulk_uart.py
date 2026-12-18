#!/usr/bin/env python3
"""Serve a deterministic bulk stream and run UNTestRig's IRQ-on receiver test."""
import argparse,http.client,json,socket,struct,threading,time,zlib,os,sys
from tcp_diagnostics import linux_tcp_info
from pathlib import Path
from rigctl import RigClient,timing
TOTAL=262144

def pattern(position,length):
    return bytes((p^(p>>8)^(p>>16)^0xa5)&255 for p in range(position,position+length))

def tcp_stats(stream):
    if sys.platform.startswith('linux'):
        try:return linux_tcp_info(stream.getsockopt(socket.IPPROTO_TCP,socket.TCP_INFO,256))
        except (OSError,ValueError) as error:return {'platform':'linux','error':str(error)}
    if os.name!='nt':return None
    import ctypes as c
    u=c.c_uint32;q=c.c_uint64
    class Info(c.Structure):
        _fields_=[('state',u),('mss',u),('connection_ms',q),('timestamps',c.c_uint8),('rtt_us',u),('min_rtt_us',u),('in_flight',u),('cwnd',u),('send_window',u),('receive_window',u),('receive_buffer',u),('bytes_out',q),('bytes_in',q),('reordered',u),('retransmitted',u),('fast_retransmits',u),('duplicate_acks',u),('timeout_episodes',u),('syn_retransmits',c.c_uint8)]
    w=c.WinDLL('Ws2_32');io=w.WSAIoctl
    io.argtypes=[c.c_size_t,u,c.c_void_p,u,c.c_void_p,u,c.POINTER(u),c.c_void_p,c.c_void_p];io.restype=c.c_int
    info=Info();version=u(0);returned=u()
    if io(stream.fileno(),0xd8000027,c.byref(version),4,c.byref(info),c.sizeof(info),c.byref(returned),None,None):
        return {'error':w.WSAGetLastError()}
    return {name:getattr(info,name) for name in ['state','mss','rtt_us','in_flight','send_window','cwnd','bytes_out','bytes_in','retransmitted','timeout_episodes']}

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('host')
    p.add_argument('--baud',type=int,choices=(115200,223722,298295),default=223722)
    p.add_argument('--timeout',type=float,default=180)
    p.add_argument('--rate',type=int,default=0,help='Limit source bytes/second for load isolation; 0 sends without pacing')
    p.add_argument('--poll-delay',type=float,default=60,help='Minimum seconds before opening result connections; keeps control traffic out of the data test')
    p.add_argument('--output',type=Path,required=True)
    a=p.parse_args()
    if a.rate<0:p.error('--rate must be nonnegative')
    if a.poll_delay<0:p.error('--poll-delay must be nonnegative')
    client=RigClient(a.host)
    before=client.request('GET','/v1/status',timeout=15)
    source={};worker=None;stream=None
    record={'build':before['build'],'baud_requested':a.baud,'bytes_requested':TOTAL,'block_max':before.get('bulk_block_max',1024),'irq_off':0,'source_rate_limit':a.rate,'source':source}
    started=time.monotonic()
    try:
        route='/v1/tests/bulk'+(str(a.baud) if a.baud!=115200 else '')
        time.sleep(2)
        stream=socket.create_connection((client.endpoint.hostname,client.endpoint.port or 8080),15)
        stream.settimeout(a.timeout)
        stream.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
        stream.sendall(f'POST {route} HTTP/1.1\r\nContent-Length: 0\r\n\r\n'.encode())
        response=http.client.HTTPResponse(stream);response.begin();reply=response.read();record['accepted']={'status':response.status,'body':reply.decode()};response.close()
        if record['accepted']['status']!=202:raise RuntimeError(str(record['accepted']))
        initial=tcp_stats(stream)
        if initial is not None:
            initial['seconds']=round(time.monotonic()-started,3);record['tcp']=[initial]
            record['tcp_scope']='Data socket, including HTTP setup; counters are cumulative from socket creation'
        def serve():
            try:
                crc=0;source_started=time.monotonic();chunk=1024 if a.rate else 65536
                for offset in range(0,TOTAL,chunk):
                    if a.rate:
                        delay=source_started+offset/a.rate-time.monotonic()
                        if delay>0:time.sleep(delay)
                    data=pattern(offset,min(chunk,TOTAL-offset));crc=zlib.crc32(data,crc);stream.sendall(data);source['queued']=offset+len(data)
                source['sent']=TOTAL;source['crc32']=f'{crc:08x}'
            except Exception as e:source['error']=str(e)
        worker=threading.Thread(target=serve,daemon=True);worker.start()
        deadline=time.monotonic()+a.timeout
        while time.monotonic()<deadline:
            time.sleep(1)
            stats=tcp_stats(stream)
            if stats is not None:
                stats['seconds']=round(time.monotonic()-started,3);record.setdefault('tcp',[]).append(stats)
            # Keep the data socket isolated: do not open extra HTTP clients
            # while the source is still blocked sending the bulk payload.
            if worker.is_alive() or time.monotonic()-started<a.poll_delay:continue
            try:r=client.request('GET','/v1/results',timeout=8)
            except (OSError,http.client.HTTPException,ValueError):continue
            if r['run']>before['run'] and not r['running']:
                record['result']=timing(r)
                if not r['passed']:
                    try:record['bulk_error']=client.request('GET','/v1/bulk-error',timeout=8)
                    except Exception as e:record['bulk_error_query']=str(e)
                record['verified']=bool(r['passed'] and r['bytes']==TOTAL and source.get('crc32')==r['crc32'])
                break
        else:raise TimeoutError('No LAN result; inspect the local screen')
    except Exception as e:record['error']=str(e)
    finally:
        if stream:stream.close()
        if worker:worker.join(1)
        record['wall_seconds']=time.monotonic()-started
        a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(record,indent=2)+'\n')
        print(json.dumps(record,indent=2),flush=True)
    if not record.get('verified'):raise SystemExit(1)
if __name__=='__main__':main()
