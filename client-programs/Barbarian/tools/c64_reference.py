"""Capture the user's C64 image through VICE's documented binary monitor.

Starts a hidden, private console instance; never changes the user's VICE config.
"""
from pathlib import Path
import subprocess,socket,struct,time,json,argparse
R=Path(__file__).resolve().parents[1]
class Monitor:
    def __init__(self,sock):self.sock=sock;self.request=0;self.events=[]
    def read(self,n):
        out=b''
        while len(out)<n:
            b=self.sock.recv(n-len(out))
            if not b:raise EOFError('VICE closed monitor')
            out+=b
        return out
    def command(self,op,body=b''):
        self.request+=1
        self.sock.sendall(struct.pack('<BBIIB',2,2,len(body),self.request,op)+body)
        while True:
            header=self.read(12);stx,version,n,kind,error,request=struct.unpack('<BBIBBI',header)
            data=self.read(n)
            if request==self.request:
                if error:raise RuntimeError((hex(op),error,data))
                return kind,data
            self.events.append((kind,data))
    def memory(self,start,end,bank=0):return self.command(1,struct.pack('<BHHBH',0,start,end,0,bank))[1][2:]
    def resume(self,seconds):self.command(0xaa);time.sleep(seconds);self.command(0x81)
    def screenshot(self,path):
        from PIL import Image
        _,d=self.command(0x84,b'\1\0');length,w,h,x,y,iw,ih,bpp=struct.unpack_from('<I6HB',d)
        n=struct.unpack_from('<I',d,length)[0];pixels=d[length+4:length+4+n]
        _,p=self.command(0x91,b'\1');palette=[];at=2
        for _ in range(int.from_bytes(p[:2],'little')):
            size=p[at];palette.extend(p[at+1:at+4]);at+=size+1
        im=Image.frombytes('P',(w,h),pixels);im.putpalette(palette+[0]*(768-len(palette)));im.save(path)

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--part',choices=['i','ii'],default='i');p.add_argument('--seconds',type=float,default=4)
    p.add_argument('--start',action='store_true')
    a=p.parse_args();out=R/'build/c64';out.mkdir(exist_ok=True)
    with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
    exe=Path('C:/Users/lwebe/Desktop/GTK3VICE-3.8-win64/bin/x64sc.exe')
    startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    args=[str(exe),'-default','-console','-binarymonitor','-binarymonitoraddress',f'ip4://127.0.0.1:{port}',
          '-logfile',str(out/f'vice-{a.part}.log'),'-warp','+sound','-autostartprgmode','1',
          '-autostart',str(out/f'barbarian-{a.part}.prg')]
    with (out/f'console-{a.part}.log').open('wb') as log:
        proc=subprocess.Popen(args,stdin=subprocess.PIPE,stdout=log,stderr=log,startupinfo=startup,cwd=exe.parent)
        try:
            sock=None
            for _ in range(150):
                try:sock=socket.create_connection(('127.0.0.1',port),timeout=1);break
                except OSError:
                    if proc.poll() is not None:raise RuntimeError(f'VICE exited {proc.returncode}')
                    time.sleep(.1)
            if sock is None:raise RuntimeError('VICE monitor did not open')
            sock.settimeout(20);m=Monitor(sock);m.command(0x81);m.resume(a.seconds)
            if a.start:
                # Skip only this disk's observed Fairlight crack-intro wait;
                # the original game and supplied disk/PRGs remain untouched.
                observed=m.memory(0xc148,0xc151)
                assert observed==bytes.fromhex('a9102c01dcd0034cc6c1'),observed.hex()
                m.command(2,struct.pack('<BHHBH',0,0xc14d,0xc14e,0,0)+b'\xea\xea')
                m.resume(8)
            (out/f'memory-{a.part}.bin').write_bytes(m.memory(0,65535))
            m.screenshot(out/f'screen-{a.part}.png')
            (out/f'registers-{a.part}.json').write_text(json.dumps(list(m.command(0x31,b'\0')[1])))
            m.command(0xbb);sock.close()
        finally:
            if proc.poll() is None:proc.terminate()
            proc.wait(timeout=10)
