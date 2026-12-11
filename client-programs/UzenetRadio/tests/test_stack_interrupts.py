"""Execute the linked GCC stack ABI helpers with an IRQ at every instruction."""
import re,runpy,sys
from pathlib import Path
ns=runpy.run_path(str(Path(__file__).with_name('test_uart_cycles.py')))
code,symbols=ns['code'],ns['symbols']
saved_order=[*range(2,18),28,29]

class StackCPU:
    def __init__(self,sp):
        self.r=[(i*7+11)&255 for i in range(32)];self.r[1]=0
        self.mem=bytearray(65536);self.sp=sp;self.C=self.Z=0;self.irq=0
        self.mem[sp+1:sp+3]=b'\x5a\xa5'
    def run(self,pc,prologue=False):
        reg=lambda x:int(x[1:])
        for _ in range(2000):
            # A timer ISR may overwrite every byte below the active stack.
            # It returns with the same registers, flags and stack pointer.
            self.mem[self.sp-48:self.sp+1]=b'\xcc'*49;self.irq+=1
            size,op,a,target=code[pc];nxt=pc+size
            assert op not in ('cli','sei','out'), ('Interrupt masking or split SP write',hex(pc),op)
            if op=='push':self.mem[self.sp]=self.r[reg(a[0])];self.sp-=1
            elif op=='pop':self.sp+=1;self.r[reg(a[0])]=self.mem[self.sp]
            elif op=='ldi':self.r[reg(a[0])]=int(a[1],0)
            elif op=='in':self.r[reg(a[0])]=(self.sp&255) if int(a[1],0)==0x3d else self.sp>>8
            elif op in ('sbiw','sub','sbc'):
                d=reg(a[0]);before=self.r[d]
                if op=='sbiw':before|=self.r[d+1]<<8;rhs=int(a[1],0)
                else:rhs=self.r[reg(a[1])]+(self.C if op=='sbc' else 0)
                result=before-rhs;self.C=int(result<0)
                self.Z=int(result==0 and (self.Z if op=='sbc' else True))
                self.r[d]=result&255
                if op=='sbiw':self.r[d+1]=(result>>8)&255
            elif op in ('breq','brne'):
                if self.Z==(op=='breq'):nxt=target
            elif op=='rjmp':nxt=target
            elif op=='ijmp':
                if prologue:return
                nxt=(self.r[30]|self.r[31]<<8)*2
            elif op=='ret':
                assert self.mem[self.sp+1:self.sp+3]==b'\x5a\xa5','Return address damaged'
                self.sp+=2;return
            else:raise AssertionError((hex(pc),op,a))
            pc=nxt
        raise AssertionError('Stack helper did not terminate')

for count in range(2,19):
    for frame in (0,1,3,9,19,32,64):
        for phase in (0,1,127,255):
            initial=0xf00+phase;c=StackCPU(initial);original=c.r.copy()
            c.r[26:28]=[frame,0];c.r[30:32]=[0x34,0x12]
            c.run(symbols['__prologue_saves__']+(18-count)*2,True)
            assert c.sp==initial-count-frame
            assert (c.r[28]|c.r[29]<<8)==c.sp
            for r in saved_order[-count:]:
                if r not in (28,29):c.r[r]^=0x77
            y=(c.r[28]|c.r[29]<<8)+frame;c.r[28:30]=[y&255,y>>8];c.r[30]=count
            c.run(symbols['__epilogue_restores__']+(18-count)*2)
            assert c.sp==initial+2
            assert all(c.r[r]==original[r] for r in saved_order[-count:]),(count,frame,phase)

# Runtime CLI remains only in kernel initialization/reset/EEPROM primitives.
allowed={'wdt_init','Initialize','SoftReset','WriteEeprom','ReadEeprom','_exit'}
name=''
for line in Path(sys.argv[1]).read_text().splitlines():
    m=re.match(r'^[0-9a-f]+ <([^>]+)>:',line)
    if m:name=m[1]
    if re.search(r'\bcli\b',line):assert name in allowed,('Foreground interrupt mask',name)
print('PASS: linked stack helpers, 476 frame/register/page cases, IRQ at every instruction, runtime CLI audit')
