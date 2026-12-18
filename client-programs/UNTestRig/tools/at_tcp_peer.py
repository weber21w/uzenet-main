"""Hold TCP test connections until the module closes them; send no payload."""
import argparse,json,os,select,socket,time
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--port',type=int,default=33334);p.add_argument('--seconds',type=int,default=900)
p.add_argument('--output',type=Path,required=True);a=p.parse_args()
peers={};events=[];end=time.monotonic()+a.seconds
def event(kind,**fields):
    events.append(dict(event=kind,wall_ns=time.time_ns(),**fields))
    a.output.write_text(json.dumps(events,indent=2)+'\n')
with socket.socket() as listener:
    listener.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1)
    listener.bind(('0.0.0.0',a.port));listener.listen(8)
    event('listening',pid=os.getpid(),port=a.port);print('Listening',a.port,'PID',os.getpid(),flush=True)
    try:
        while time.monotonic()<end:
            for s in select.select([listener,*peers],[],[],1)[0]:
                if s is listener:
                    connection,address=listener.accept();peers[connection]=address
                    event('accepted',peer=list(address));continue
                try:data=s.recv(1024)
                except ConnectionError:data=b''
                if not data:
                    event('closed',peer=list(peers.pop(s)));s.close()
                else:event('unexpected_payload',bytes=len(data))
    finally:
        for s in peers:s.close()
        event('stopped')
