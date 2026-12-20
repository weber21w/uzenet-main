"""Host view of the translated Base 1 code: builds src/avr/base_core.s, runs it in
avr_core.c and shows its memory at NES addresses."""
import ctypes as C,json,subprocess
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/jungle/base';J=R/'build/jungle'
class Core:
    def __init__(self):
        O.mkdir(exist_ok=True)
        (O/'host.s').write_text('''.section .vectors\n jmp 0\n.section .text\n.global main,ApuWrite,sample_request\nmain: ret
ApuWrite:
 lds r30,host_log
 ldi r31,hi8(host_port)
 st Z+,r24
 st Z+,r22
 sts host_log,r30
 ret
.section .bss
.balign 256
host_port: .space 256
host_log: .space 1
sample_request: .space 1
''')
        run=lambda c:subprocess.run(list(map(str,c)),check=True,capture_output=True,text=True).stdout
        run(['avr-gcc','-mmcu=atmega644','-mrelax','-nostartfiles','-Wl,-u,SoundTick','-x','assembler-with-cpp',R/'src/avr/base_core.s',R/'src/avr/base_sound.s',O/'host.s','-o',O/'core.elf'])
        run(['avr-objcopy','-O','binary','-j','.text','-j','.data',O/'core.elf',O/'core.bin'])
        so=O/'avr_core.so';src=R/'tools/avr_core.c'
        if not so.exists() or so.stat().st_mtime<src.stat().st_mtime:run(['cc','-O2','-shared','-fPIC',src,'-o',so])
        self.lib=C.CDLL(str(so));self.lib.run.restype=C.c_uint32
        self.flash=(C.c_uint16*32768).in_dll(self.lib,'flash');self.mem=(C.c_uint8*0x1200).in_dll(self.lib,'mem')
        b=(O/'core.bin').read_bytes();C.memmove(self.flash,b,len(b));self.size=len(b)
        self.sym={l.split()[2]:int(l.split()[0],16)&0x7fffff for l in run(['avr-nm',O/'core.elf']).splitlines()}
        self.info=json.loads((J/'base-ram.json').read_text());self.map={}
        for a,r in self.info['zero'].items():self.map[int(a,16)]=self.sym['base_scratch']+self.info['scratch'].index(r)
        for a in self.info['single']:self.map[a]=self.sym[f'nes_{a:03x}']
        for k,v in self.info['kinds'].items():
            for a,f in v['fields'].items():
                for n in range(v['count']):self.map[int(a,16)+n]=self.sym[f'nes_{k}']+f+n*v['stride']
        self.cycles=C.c_uint32.in_dll(self.lib,'cycles')
    def load(self,ram):
        """NES RAM image -> AVR variables"""
        C.memset(self.mem,0,0x1200)
        for a,m in self.map.items():self.mem[m]=ram[a]
    def __getitem__(self,a):return self.mem[self.map[a]]
    def __setitem__(self,a,v):self.mem[self.map[a]]=v
    def call(self,name,r24=0):
        self.mem[24]=r24;return self.tick(r24,0,name)
    def tick(self,p1,p2=0,name='BaseTick'):
        m=self.mem;m[0x5d]=0xff;m[0x5e]=0x10;m[24]=p1;m[22]=p2;m[1]=0;self.cycles.value=0
        e=self.lib.run(self.sym[name]//2,2000000)
        if e:raise RuntimeError(hex(e))
        return self.cycles.value
if __name__=='__main__':
    c=Core();print('flash',c.size,'cells',len(c.map))
