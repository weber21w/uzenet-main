"""Execute the linked scanout instruction subset and check pixels/cycle spacing.

This focused AVR model is independent of the assembly macros. It is not a
hardware/emulator substitute; it verifies the actual linked loads, pointers,
branches and OUT cadence for all 144 lines of the non-scrolling 4bpp profile.
"""
import json
from pathlib import Path
import re
import unittest
try:
    from paths import artifact
except ModuleNotFoundError:
    def artifact(profile,suffix):
        return Path(__file__).resolve().parents[1]/'build/audio-fifo'/('SFA2-walk'+suffix)

ROOT = Path(__file__).resolve().parents[1]

def symbols(profile):
    return {name:int(addr,16)&65535 for addr,_,name in
            (line.split() for line in artifact(profile,'.sym').read_text().splitlines() if len(line.split())==3)}

class AVR:
    def __init__(self, profile):
        self.code={}
        for line in artifact(profile,'.lss').read_text().splitlines():
            m=re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2}\s+)+)\s*(\w+)\s*(.*)',line)
            if m:
                pc,raw,op,args=m.groups()
                target=re.search(r';\s*0x([0-9a-f]+)',args)
                self.code[int(pc,16)]=(len(raw.split()),op,args.split(';')[0].strip(),int(target[1],16) if target else None)
        self.r=[0]*32; self.mem=bytearray(65536); self.flash=bytearray(65536)
        self.pc=0; self.cycles=0; self.c=0; self.z=0; self.t=0; self.s=0; self.n=0
        self.stack=[]; self.calls=[]; self.outputs=[]; self.syncs=[]; self.sync_rises=[]
    def word(self,r): return self.r[r] | self.r[r+1]<<8
    def setword(self,r,v): self.r[r]=v&255; self.r[r+1]=(v>>8)&255
    def stack_allocation(self,pc):
        # Only GCC's RCALL-next allocation followed by a frame-pointer read.
        # A real RCALL-next/RET delay must retain ordinary call semantics.
        size,op,_,target=self.code[pc]
        if op!='rcall' or target!=pc+size:return False
        at=target
        for _ in range(32):
            size,op,arg,target=self.code[at]
            if op=='rcall' and target==at+size:at=target;continue
            if op=='push' and arg=='r1':at+=size;continue
            return op=='in' and arg.split(',')[-1].strip() in ('0x3d','0x3e')
        return False
    def run(self,start,stop):
        self.pc=start
        for _ in range(getattr(self,'instruction_limit',1000000)):
            if self.pc==stop: return
            if hasattr(self,"before_step") and self.before_step():return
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
                v=self.r[dst]+rhs+carry if op in ('add','adc') else self.r[dst]-rhs-carry
                lhs=self.r[dst];result=v&255
                overflow=((lhs&rhs&~result)|(~lhs&~rhs&result)) if op in ('add','adc') else ((lhs&~rhs&~result)|(~lhs&rhs&result))
                self.n=(result>>7)&1; self.s=((result^overflow)>>7)&1
                old_z=self.z
                self.c=int(v<0 or v>255); self.z=int((v&255)==0)
                if op in ('sbc','sbci','cpc'):self.z &= old_z
                if op not in ('cp','cpc','cpi'): self.r[dst]=v&255
            elif op in ('eor','and','andi','or','ori'):
                d=reg(a[0]); rhs=int(a[1],0) if op in ('andi','ori') else self.r[reg(a[1])]
                self.r[d]=self.r[d]^rhs if op=='eor' else (self.r[d]|rhs if op in ('or','ori') else self.r[d]&rhs)
                self.z=int(self.r[d]==0); self.n=(self.r[d]>>7)&1; self.s=self.n
            elif op=='swap':
                d=reg(a[0]);v=self.r[d];self.r[d]=((v<<4)|(v>>4))&255
            elif op=='com':
                d=reg(a[0]);self.r[d]^=255;self.c=1;self.z=int(self.r[d]==0);self.n=self.r[d]>>7;self.s=self.n
            elif op=='neg':
                d=reg(a[0]);self.r[d]=(-self.r[d])&255;self.c=int(self.r[d]!=0);self.z=int(self.r[d]==0);self.n=self.r[d]>>7;self.s=self.n^(self.r[d]==128)
            elif op=='in':self.r[reg(a[0])]=self.io_read(int(a[1],0))
            elif op in ('mul','muls','mulsu'):
                lhs,rhs=self.r[reg(a[0])],self.r[reg(a[1])]
                if op!='mul' and lhs&128:lhs-=256
                if op=='muls' and rhs&128:rhs-=256
                product=(lhs*rhs)&65535;self.setword(0,product);self.c=product>>15;self.z=int(product==0);cost=2
            elif op in ('lsr','ror','asr'):
                d=reg(a[0]); v=self.r[d]
                self.r[d]=(v>>1)|((self.c<<7) if op=='ror' else (v&128) if op=='asr' else 0)
                self.c=v&1; self.z=int(self.r[d]==0);self.n=self.r[d]>>7;self.s=self.c
            elif op in ('ld','lpm','st'):
                pointer=a[0] if op=='st' else a[1]
                p={'X':26,'Y':28,'Z':30}[pointer.lstrip('-')[0]]
                addr=self.word(p)
                if pointer.startswith('-'):
                    addr=(addr-1)&65535;self.setword(p,addr)
                if op=='st': self.mem[addr]=self.r[reg(a[1])]
                else: self.r[reg(a[0])]=(self.flash if op=='lpm' else self.mem)[addr]
                if pointer.endswith('+'): self.setword(p,addr+1)
                cost=3 if op=='lpm' else 2
            elif op=='lds': self.r[reg(a[0])]=self.mem[int(a[1],0)]; cost=2
            elif op=='sts': self.mem[int(a[0],0)]=self.r[reg(a[1])]; cost=2
            elif op in ('ldd','std'):
                pointer=a[0] if op=='std' else a[1]
                base,offset=pointer.split('+');address=self.word({'Y':28,'Z':30}[base])+int(offset,0)
                if op=='ldd':self.r[reg(a[0])]=self.mem[address]
                else:self.mem[address]=self.r[reg(a[1])]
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
                d=reg(a[0]); self.r[d]=(self.r[d]+(1 if op=='inc' else -1))&255; self.z=int(self.r[d]==0);self.n=self.r[d]>>7;self.s=self.n^(self.r[d]==(128 if op=='inc'else 127))
            elif op in ('adiw','sbiw'):
                d=reg(a[0]);old=self.word(d);v=old+(1 if op=='adiw' else -1)*int(a[1],0)
                self.setword(d,v);self.z=int((v&65535)==0);self.c=int(v<0 or v>65535);self.n=(v>>15)&1;overflow=((~old&v)if op=='adiw'else(old&~v))>>15&1;self.s=self.n^overflow;cost=2
            elif op=='bst':self.t=(self.r[reg(a[0])]>>int(a[1]))&1
            elif op=='bld':
                d=reg(a[0]);bit=int(a[1]);self.r[d]=(self.r[d]&~(1<<bit))|(self.t<<bit)
            elif op in ('brts','brtc'):
                if self.t==(op=='brts'):nextpc=target;cost=2
            elif op in ('set','clt'):self.t=int(op=='set')
            elif op in ('sec','clc'):self.c=int(op=='sec')
            elif op in ('cli','sei'):pass
            elif op=='ijmp': nextpc=self.word(30)*2; cost=2
            elif op in ('rjmp','jmp','call','rcall'):
                # GCC uses RCALL to the next instruction as a two-byte
                # local stack allocation, discarded later by POPs.
                if op=='rcall' and self.stack_allocation(self.pc):self.stack.extend((0,0))
                elif op in ('call','rcall'): self.calls.append(nextpc)
                nextpc=target; cost={'rjmp':2,'jmp':3,'call':4,'rcall':3}[op]
            elif op=='ret':
                if not self.calls: return
                nextpc=self.calls.pop(); cost=4
            elif op in ('breq','brne','brcs','brlo','brcc'):
                take={'breq':self.z,'brne':not self.z,'brcs':self.c,'brlo':self.c,'brcc':not self.c}[op]
                if take: nextpc=target; cost=2
            elif op in ('brpl','brmi'):
                if self.n==(op=='brmi'):nextpc=target;cost=2
            elif op in ('brlt','brge'):
                if self.s==(op=='brlt'):nextpc=target;cost=2
            elif op in ('sbrc','sbrs'):
                bit=(self.r[reg(a[0])]>>int(a[1]))&1
                if bit==(op=='sbrs'):
                    skipped=self.code[nextpc][0]; nextpc+=skipped; cost+=skipped//2
            elif op=='cpse':
                if self.r[reg(a[0])]==self.r[reg(a[1])]:
                    skipped=self.code[nextpc][0];nextpc+=skipped;cost+=skipped//2
            elif op in ('sbic','sbis'):
                bit=(self.mem[32+int(a[0],0)]>>int(a[1]))&1
                if bit==(op=='sbis'):
                    skipped=self.code[nextpc][0];nextpc+=skipped;cost+=skipped//2
            elif op in ('cbi','sbi'):
                cost=2
                port,bit=int(a[0],0),int(a[1]);mask=1<<bit
                self.mem[32+port]=(self.mem[32+port]&~mask)|(mask if op=='sbi' else 0)
                if op=='cbi' and a==['0x05','0']: self.syncs.append(self.cycles)
                if op=='sbi' and a==['0x05','0']: self.sync_rises.append(self.cycles)
                if hasattr(self,'io_bit'):self.io_bit(int(a[0],0),int(a[1],0),op=='sbi')
            elif op=='nop': pass
            else: raise AssertionError(f'Unsupported instruction {self.pc:x}: {op} {arg}')
            self.cycles+=cost; self.pc=nextpc
        raise AssertionError('Instruction limit reached')

