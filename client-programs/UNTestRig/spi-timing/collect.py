import socket,argparse,time,json,os
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--output',type=Path,required=True);p.add_argument('--port',type=int,default=33336);a=p.parse_args()
a.output.parent.mkdir(parents=True,exist_ok=True)
print('SPI collector PID',os.getpid(),flush=True)
with socket.socket() as s:
    s.setsockopt(socket.SOL_SOCKET,socket.SO_REUSEADDR,1);s.bind(('0.0.0.0',a.port));s.listen(2)
    c,addr=s.accept();print('connected',addr,flush=True)
    with c,a.output.open('wb') as f:
        while True:
            data=c.recv(4096)
            if not data:break
            f.write(data);f.flush();print(data.decode('ascii','replace'),end='',flush=True)
