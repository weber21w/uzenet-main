"""Bounded LR35902 routine executor for offline asset extraction.

No PPU, interrupts, timers or audio emulation. ROM banking plus flat work RAM
are sufficient for pure room expansion routines. Never use this as a game
emulator or as evidence of cycle-accurate hardware behavior.
"""
class GB:
    def __init__(self, rom):
        self.rom=rom
        self.mem=bytearray(65536)
        self.r=[0]*8  # B C D E H L (HL) A
        self.f=0
        self.sp=0xD000
        self.pc=0
        self.bank=1
        self.steps=0
        self.audio_writes=[]

    def read(self,a):
        a &= 65535
        if a<0x4000: return self.rom[a]
        if a<0x8000:
            offset=self.bank*0x4000+a-0x4000
            if offset>=len(self.rom): raise ValueError(f'ROM bank {self.bank:02X} out of range')
            return self.rom[offset]
        if 0xE000<=a<0xFE00: a-=0x2000
        return self.mem[a]

    def write(self,a,v):
        a &= 65535; v &=255
        if 0x2000<=a<0x3000: self.bank=(self.bank&256)|v; return
        if 0x3000<=a<0x4000: self.bank=(self.bank&255)|((v&1)<<8); return
        if a<0x8000: return
        if 0xE000<=a<0xFE00: a-=0x2000
        if 0xFF10<=a<=0xFF3F: self.audio_writes.append((self.steps,a,v))
        self.mem[a]=v

    def pair(self,p):
        return self.sp if p==3 else self.r[p*2]*256+self.r[p*2+1]

    def setpair(self,p,v):
        v &=65535
        if p==3: self.sp=v
        else: self.r[p*2]=v>>8; self.r[p*2+1]=v&255

    def reg(self,n): return self.read(self.pair(2)) if n==6 else self.r[n]
    def setreg(self,n,v):
        if n==6: self.write(self.pair(2),v)
        else: self.r[n]=v&255

    def byte(self):
        v=self.read(self.pc); self.pc=(self.pc+1)&65535; return v
    def word(self):
        lo=self.byte(); return lo+self.byte()*256
    def push(self,v):
        self.sp=(self.sp-1)&65535; self.write(self.sp,v>>8)
        self.sp=(self.sp-1)&65535; self.write(self.sp,v)
    def pop(self):
        lo=self.read(self.sp); self.sp=(self.sp+1)&65535
        hi=self.read(self.sp); self.sp=(self.sp+1)&65535
        return lo+hi*256
    def condition(self,n):
        return (not self.f&128, bool(self.f&128), not self.f&16, bool(self.f&16))[n]

    def alu(self,op,b):
        a=self.r[7]; carry=bool(self.f&16)
        if op in (0,1):
            c=carry if op==1 else 0; v=a+b+c
            self.f=(128 if not v&255 else 0)|(32 if (a&15)+(b&15)+c>15 else 0)|(16 if v>255 else 0)
        elif op in (2,3,7):
            c=carry if op==3 else 0; v=a-b-c
            self.f=64|(128 if not v&255 else 0)|(32 if (a&15)<(b&15)+c else 0)|(16 if v<0 else 0)
        else:
            v=(a&b) if op==4 else (a^b) if op==5 else (a|b)
            self.f=(128 if v==0 else 0)|(32 if op==4 else 0)
        if op!=7: self.r[7]=v&255

    def step(self):
        origin=self.pc; op=self.byte(); self.steps+=1
        x,y,z=op>>6,(op>>3)&7,op&7
        p,q=y>>1,y&1
        if x==1:
            if op==0x76: raise ValueError('HALT outside supported pure routine')
            self.setreg(y,self.reg(z)); return
        if x==2: self.alu(y,self.reg(z)); return
        if x==0:
            if z==0:
                if y==0: return
                if y==1:
                    a=self.word(); self.write(a,self.sp&255); self.write(a+1,self.sp>>8); return
                if y==2: raise ValueError('STOP outside supported pure routine')
                off=self.byte(); off=off-256 if off&128 else off
                if y==3 or self.condition(y-4): self.pc=(self.pc+off)&65535
            elif z==1:
                if not q: self.setpair(p,self.word())
                else:
                    a=self.pair(2); b=self.pair(p); v=a+b
                    self.f=(self.f&128)|(32 if (a&4095)+(b&4095)>4095 else 0)|(16 if v>65535 else 0)
                    self.setpair(2,v)
            elif z==2:
                a=self.pair(p if p<2 else 2)
                if q: self.r[7]=self.read(a)
                else: self.write(a,self.r[7])
                if p>=2: self.setpair(2,a+(1 if p==2 else -1))
            elif z==3: self.setpair(p,self.pair(p)+(1 if not q else -1))
            elif z in (4,5):
                a=self.reg(y); v=(a+(1 if z==4 else -1))&255
                self.f=(self.f&16)|(128 if v==0 else 0)|(64 if z==5 else 0)|(32 if ((a&15)==(15 if z==4 else 0)) else 0)
                self.setreg(y,v)
            elif z==6: self.setreg(y,self.byte())
            else:
                a=self.r[7]; c=bool(self.f&16)
                if y<4:
                    bit=(a>>7) if y in (0,2) else a&1
                    v=((a<<1)|(bit if y==0 else c)) if y in (0,2) else ((a>>1)|((bit if y==1 else c)<<7))
                    self.r[7]=v&255; self.f=bit*16
                elif y==4:
                    correction=0
                    if self.f&32 or (not self.f&64 and (a&15)>9): correction|=6
                    if c or (not self.f&64 and a>0x99): correction|=0x60; c=True
                    a=(a+(-correction if self.f&64 else correction))&255
                    self.r[7]=a; self.f=(self.f&64)|(128 if a==0 else 0)|(16 if c else 0)
                elif y==5: self.r[7]^=255; self.f|=96
                elif y==6: self.f=(self.f&128)|16
                else: self.f=(self.f&128)|(0 if c else 16)
            return
        if z==0:
            if y<4:
                if self.condition(y): self.pc=self.pop()
            elif y in (4,6):
                a=0xFF00+self.byte()
                if y==4: self.write(a,self.r[7])
                else: self.r[7]=self.read(a)
            else:
                b=self.byte(); a=self.sp; v=a+(b-256 if b&128 else b)
                self.f=(32 if (a&15)+(b&15)>15 else 0)|(16 if (a&255)+b>255 else 0)
                self.setpair(3 if y==5 else 2,v)
        elif z==1:
            if not q:
                v=self.pop()
                if p==3: self.r[7]=v>>8; self.f=v&0xF0
                else: self.setpair(p,v)
            elif p in (0,1): self.pc=self.pop()
            elif p==2: self.pc=self.pair(2)
            else: self.sp=self.pair(2)
        elif z==2:
            if y<4:
                a=self.word()
                if self.condition(y): self.pc=a
            else:
                a=0xFF00+self.r[1] if y in (4,6) else self.word()
                if y in (4,5): self.write(a,self.r[7])
                else: self.r[7]=self.read(a)
        elif z==3:
            if y==0: self.pc=self.word()
            elif y==1:
                cb=self.byte(); group,n,target=cb>>6,(cb>>3)&7,cb&7; a=self.reg(target)
                if group==1: self.f=(self.f&16)|32|(0 if a&(1<<n) else 128)
                elif group==2: self.setreg(target,a&~(1<<n))
                elif group==3: self.setreg(target,a|(1<<n))
                else:
                    c=bool(self.f&16)
                    bit=(a>>7) if n in (0,2,4) else a&1
                    if n==0: v=(a<<1)|(a>>7)
                    elif n==1: v=(a>>1)|(a<<7)
                    elif n==2: v=(a<<1)|c
                    elif n==3: v=(a>>1)|(c<<7)
                    elif n==4: v=a<<1
                    elif n==5: v=(a>>1)|(a&128)
                    elif n==6: v=(a>>4)|(a<<4); bit=0
                    else: v=a>>1
                    v&=255; self.setreg(target,v); self.f=(128 if v==0 else 0)|bit*16
            elif y not in (6,7): raise ValueError(f'Illegal opcode {op:02X}')
        elif z==4:
            if y>=4: raise ValueError(f'Illegal opcode {op:02X}')
            a=self.word()
            if self.condition(y): self.push(self.pc); self.pc=a
        elif z==5:
            if not q: self.push((self.r[7]<<8)|self.f if p==3 else self.pair(p))
            elif p==0:
                a=self.word(); self.push(self.pc); self.pc=a
            else: raise ValueError(f'Illegal opcode {op:02X}')
        elif z==6: self.alu(y,self.byte())
        else: self.push(self.pc); self.pc=y*8

    def run(self,start,stop=0xFFFF,limit=200000):
        self.pc=start
        for _ in range(limit):
            if self.pc==stop: return
            self.step()
        raise ValueError(f'Routine limit: bank={self.bank:02X} PC={self.pc:04X}')
