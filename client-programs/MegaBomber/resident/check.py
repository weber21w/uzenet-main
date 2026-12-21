"""Own an isolated CUzeBox process and audit real resident map transitions."""
from pathlib import Path
import argparse,hashlib,json,os,re,shutil,socket,subprocess,time

ROOT=Path(__file__).resolve().parents[1]
EXE=Path('/home/datastream/dev/cuzebox-ex/cuzebox')
TC=Path(os.environ.get('AVR_BIN','/home/datastream/toolchains/avr-gcc-7.3/bin'))

def symbols(m):
    text=subprocess.check_output([TC/'avr-nm','-n',ROOT/f'.resident-prototype-map{m}/resident.elf'],text=True)
    return {n:int(a,16) for a,t,n in re.findall(r'^([0-9a-fA-F]+)\s+(\w)\s+(\S+)$',text,re.M)}

class Emu:
    def __init__(self,port):
        self.s=socket.create_connection(('127.0.0.1',port),timeout=15)
        self.f=self.s.makefile('rwb');self.f.readline()
    def cmd(self,c):
        self.f.write((c+'\n').encode());self.f.flush();r=json.loads(self.f.readline())
        assert r.get('ok'),(c,r)
        return r
    def wait(self,timeout=40):
        end=time.monotonic()+timeout
        while time.monotonic()<end:
            r=self.cmd('GET_STATE')
            if r['paused']:return r
            time.sleep(.01)
        raise AssertionError(('emulator timeout',self.cmd('READ_REGS')))
    def frames(self,n):
        self.cmd(f'RUN_FRAMES {n}');self.wait()
    def key(self,mask,n=4):
        self.cmd(f'SET_INPUT 0 {mask} 100000');self.frames(n)
        self.cmd('CLEAR_INPUT 0');self.frames(20)
    def block(self,region,at,n):
        return bytes(sum((self.cmd(f'READ_MEM {region} {at+i} {min(128,n-i)}')['values']for i in range(0,n,128)),[]))
    def read(self,sy,name,n=1):return self.block('SRAM',sy[name]&4095,n)
    def put(self,sy,name,v):return self.cmd(f'WRITE_MEM SRAM {sy[name]&4095} '+' '.join(map(str,v)))
    def stop(self,sy,name):
        pc=sy[name]//2;self.cmd(f'RUN_TO {pc}');self.wait()
        r=self.cmd('READ_REGS');assert r['pc']&0x7fff==pc,(name,r)
        return r

if __name__=='__main__':
    from check_all import main
    main()
