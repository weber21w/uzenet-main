"""Focused linked-instruction AVR interpreter for SPI timing checks.

Adapted from uzenet-main client-programs/LinksAwakening/tools/test_scanout.py
(GPL-3.0-or-later). No interrupts or physical pin delays are modeled. Instruction
start cycles are used consistently; unsupported instructions fail closed.
"""
import re
import subprocess
from functools import lru_cache

@lru_cache(maxsize=None)
def instructions(elf):
    code = {}
    listing = subprocess.check_output(['avr-objdump','-dz',str(elf)],text=True)
    for line in listing.splitlines():
        m=re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2}\s+)+)\s*(\w+)\s*(.*)',line)
        if m:
            pc,raw,op,args=m.groups()
            target=re.search(r';\s*0x([0-9a-f]+)',args)
            if not target and op in ('call','jmp'):
                target=re.match(r'0x([0-9a-f]+)',args)
            code[int(pc,16)]=(len(raw.split()),op,args.split(';')[0].strip(),int(target[1],16) if target else None)
    return code

class AVR:
    def __init__(self, elf):
        self.code=instructions(elf)
        self.r=[0]*32; self.mem=bytearray(65536); self.flash=bytearray(65536)
        self.pc=0; self.cycles=0; self.c=0; self.z=0; self.n=0; self.v=0; self.t=0
        self.stack=[]; self.calls=[]; self.outputs=[]; self.syncs=[]; self.sync_rises=[]; self.cli_times=[]
    def io_read(self,port): return self.mem[port+32]
    def word(self,r): return self.r[r] | self.r[r+1]<<8
    def setword(self,r,v): self.r[r]=v&255; self.r[r+1]=(v>>8)&255
    def run(self,start,stop):
        self.pc=start
        for _ in range(1000000):
            if self.pc==stop: return
            size,op,arg,target=self.code[self.pc]
            nextpc=self.pc+size; cost=1
            a=[s.strip() for s in arg.split(',')] if arg else []
            reg=lambda s:int(s[1:])
            if op=='ldi': self.r[reg(a[0])]=int(a[1],0)
            elif op=='mov': self.r[reg(a[0])]=self.r[reg(a[1])]
            elif op=='movw': self.setword(reg(a[0]),self.word(reg(a[1])))
            elif op in ('add','adc','sub','sbc','cp','cpc','cpi','subi','sbci'):
                dst=reg(a[0]); rhs=int(a[1],0) if op in ('cpi','subi','sbci') else self.r[reg(a[1])]
                carry=self.c if op in ('adc','sbc','cpc','sbci') else 0
                lhs=self.r[dst];old_z=self.z
                v=lhs+rhs+carry if op in ('add','adc') else lhs-rhs-carry
                self.v=int(bool((~(lhs^rhs) if op in ('add','adc') else lhs^rhs)&(lhs^(v&255))&128))
                self.c=int(v<0 or v>255); self.z=int((v&255)==0 and (old_z if op in ('sbc','sbci','cpc') else 1)); self.n=(v>>7)&1
                if op not in ('cp','cpc','cpi'): self.r[dst]=v&255
            elif op in ('eor','and','andi','or','ori'):
                d=reg(a[0]); rhs=int(a[1],0) if op in ('andi','ori') else self.r[reg(a[1])]
                self.r[d]=self.r[d]^rhs if op=='eor' else (self.r[d]|rhs if op in ('or','ori') else self.r[d]&rhs)
                self.z=int(self.r[d]==0); self.n=self.r[d]>>7;self.v=0
            elif op=='swap':
                d=reg(a[0]);v=self.r[d];self.r[d]=((v<<4)|(v>>4))&255
            elif op=='neg':
                d=reg(a[0]);self.c=int(self.r[d]!=0);self.r[d]=(-self.r[d])&255
                self.z=int(self.r[d]==0);self.n=self.r[d]>>7;self.v=int(self.r[d]==128)
            elif op=='com':
                d=reg(a[0]);self.r[d]^=255;self.c=1;self.z=int(self.r[d]==0); self.n=self.r[d]>>7
            elif op=='in':self.r[reg(a[0])]=self.io_read(int(a[1],0))
            elif op=='mul':
                self.setword(0,self.r[reg(a[0])]*self.r[reg(a[1])]); cost=2
            elif op=='bst': self.t=(self.r[reg(a[0])]>>int(a[1]))&1
            elif op in ('clc','sec'): self.c=int(op=='sec')
            elif op=='bld':
                d=reg(a[0]);bit=int(a[1]);self.r[d]=(self.r[d]&~(1<<bit))|(self.t<<bit)
            elif op in ('lsr','ror','asr'):
                d=reg(a[0]); v=self.r[d]
                self.r[d]=(v>>1)|((self.c<<7) if op=='ror' else (v&128) if op=='asr' else 0)
                self.c=v&1; self.z=int(self.r[d]==0); self.n=self.r[d]>>7
            elif op=='lpm' and not a:
                self.r[0]=self.flash[self.word(30)];cost=3
            elif op in ('ld','ldd','lpm','st','std'):
                store=op in ('st','std')
                pointer=a[0] if store else a[1]
                p={'X':26,'Y':28,'Z':30}[pointer.lstrip('-')[0]]
                if pointer.startswith('-'): self.setword(p,self.word(p)-1)
                addr=(self.word(p)+(int(pointer.split('+')[1],0) if op in ('ldd','std') else 0))&65535
                if store: self.mem[addr]=self.r[reg(a[1])]
                else: self.r[reg(a[0])]=(self.flash if op=='lpm' else self.mem)[addr]
                if pointer.endswith('+'): self.setword(p,addr+1)
                cost=3 if op=='lpm' else 2
            elif op=='lds':
                addr=int(a[1],0)
                self.r[reg(a[0])]=self.read_data(addr) if hasattr(self,'read_data') else self.mem[addr]
                cost=2
            elif op=='sts':
                addr=int(a[0],0);value=self.r[reg(a[1])]
                if hasattr(self,'write_data'):self.write_data(addr,value)
                else:self.mem[addr]=value
                cost=2
            elif op=='out':
                port=int(a[0],0);value=self.r[reg(a[1])]
                self.outputs.append((self.cycles,port,value))
                if hasattr(self,'io_write'):self.io_write(port,value)
            elif op in ('push','pop'):
                if op=='push': self.stack.append(self.r[reg(a[0])])
                else: self.r[reg(a[0])]=self.stack.pop()
                cost=2
            elif op in ('inc','dec'):
                d=reg(a[0]); self.r[d]=(self.r[d]+(1 if op=='inc' else -1))&255; self.z=int(self.r[d]==0); self.n=self.r[d]>>7
            elif op in ('adiw','sbiw'):
                d=reg(a[0]);v=self.word(d)+(1 if op=='adiw' else -1)*int(a[1],0)
                self.setword(d,v);self.c=int(v<0 or v>65535);self.z=int((v&65535)==0);cost=2
            elif op=='ijmp':
                nextpc=self.word(30)*2; cost=2
            elif op in ('rjmp','jmp','call','rcall'):
                if op in ('call','rcall'): self.calls.append(nextpc)
                nextpc=target; cost={'rjmp':2,'jmp':3,'call':4,'rcall':3}[op]
            elif op=='ret':
                if not self.calls: return
                nextpc=self.calls.pop(); cost=4
            elif op in ('breq','brne','brcs','brcc','brpl','brmi','brge','brlt'):
                take={'breq':self.z,'brne':not self.z,'brcs':self.c,'brcc':not self.c,'brpl':not self.n,'brmi':self.n,'brge':not(self.n^self.v),'brlt':self.n^self.v}[op]
                if take: nextpc=target; cost=2
            elif op=='cpse':
                if self.r[reg(a[0])]==self.r[reg(a[1])]:
                    skipped=self.code[nextpc][0];nextpc+=skipped;cost+=skipped//2
            elif op in ('sbrc','sbrs'):
                bit=(self.r[reg(a[0])]>>int(a[1]))&1
                if bit==(op=='sbrs'):
                    skipped=self.code[nextpc][0]; nextpc+=skipped; cost+=skipped//2
            elif op in ('sbic','sbis'):
                bit=(self.io_read(int(a[0],0))>>int(a[1]))&1
                if bit==(op=='sbis'):
                    skipped=self.code[nextpc][0];nextpc+=skipped;cost+=skipped//2
            elif op in ('cbi','sbi'):
                cost=2
                if op=='cbi' and a==['0x05','0']: self.syncs.append(self.cycles)
                if op=='sbi' and a==['0x05','0']: self.sync_rises.append(self.cycles)
                if hasattr(self,'io_bit'):self.io_bit(int(a[0],0),int(a[1],0),op=='sbi')
            elif op=='cli': self.cli_times.append(self.cycles)
            elif op in ('nop','sei'): pass
            else: raise AssertionError(f'Unsupported instruction {self.pc:x}: {op} {arg}')
            self.cycles+=cost; self.pc=nextpc
        raise AssertionError('Instruction limit reached')

