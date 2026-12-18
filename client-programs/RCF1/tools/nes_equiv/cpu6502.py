"""Minimal NMOS 6502 interpreter (documented opcodes) for running original
R.C. Pro-Am routines against the C port. Decimal mode unused by the game."""
class CPU:
    def __init__(s,mem):
        s.m=mem; s.a=s.x=s.y=0; s.sp=0xFD; s.pc=0; s.c=s.z=s.n=s.v=0; s.i=1; s.d=0
    def rd(s,a): return s.m[a&0xFFFF]
    def wr(s,a,v): s.m[a&0xFFFF]=v&0xFF
    def nz(s,v): v&=0xFF; s.z=int(v==0); s.n=v>>7; return v
    def push(s,v): s.wr(0x100+s.sp,v); s.sp=(s.sp-1)&0xFF
    def pull(s): s.sp=(s.sp+1)&0xFF; return s.rd(0x100+s.sp)
    def p(s): return s.c|s.z<<1|s.i<<2|s.d<<3|1<<4|1<<5|s.v<<6|s.n<<7
    def setp(s,v): s.c=v&1;s.z=v>>1&1;s.i=v>>2&1;s.d=v>>3&1;s.v=v>>6&1;s.n=v>>7&1
    def fetch(s): v=s.rd(s.pc); s.pc=(s.pc+1)&0xFFFF; return v
    def w(s): lo=s.fetch(); return lo|s.fetch()<<8
    def adc(s,v):
        r=s.a+v+s.c; s.v=int(((s.a^r)&(v^r)&0x80)!=0); s.c=int(r>0xFF); s.a=s.nz(r)
    def sbc(s,v): s.adc(v^0xFF)
    def cmp(s,r,v): t=(r-v)&0x1FF; s.c=int(r>=v); s.nz(t)
    def call(s,addr,max_steps=200000):
        s.push(0xFF); s.push(0xFE)          # return to $FFFF sentinel
        s.pc=addr; steps=0
        while s.pc!=0xFFFF:
            s.step(); steps+=1
            if steps>max_steps: raise RuntimeError('runaway at %04x'%s.pc)
    def addr(s,mode):
        if mode=='imm': a=s.pc; s.pc=(s.pc+1)&0xFFFF; return a
        if mode=='zp': return s.fetch()
        if mode=='zpx': return (s.fetch()+s.x)&0xFF
        if mode=='zpy': return (s.fetch()+s.y)&0xFF
        if mode=='abs': return s.w()
        if mode=='abx': return (s.w()+s.x)&0xFFFF
        if mode=='aby': return (s.w()+s.y)&0xFFFF
        if mode=='izx': z=(s.fetch()+s.x)&0xFF; return s.rd(z)|s.rd((z+1)&0xFF)<<8
        if mode=='izy': z=s.fetch(); return ((s.rd(z)|s.rd((z+1)&0xFF)<<8)+s.y)&0xFFFF
        raise ValueError(mode)
    def step(s):
        op=s.fetch(); e=OPS.get(op)
        if e is None: raise RuntimeError('opcode %02x at %04x'%(op,(s.pc-1)&0xFFFF))
        e(s)
OPS={}
def reg(ops,fn):
    for op,mode in ops.items(): OPS[op]=(lambda m: (lambda s: fn(s,m)))(mode)
G={'imm':0,'zp':0,'zpx':0,'abs':0,'abx':0,'aby':0,'izx':0,'izy':0}
reg({0xA9:'imm',0xA5:'zp',0xB5:'zpx',0xAD:'abs',0xBD:'abx',0xB9:'aby',0xA1:'izx',0xB1:'izy'},lambda s,m: setattr(s,'a',s.nz(s.rd(s.addr(m)))))
reg({0xA2:'imm',0xA6:'zp',0xB6:'zpy',0xAE:'abs',0xBE:'aby'},lambda s,m: setattr(s,'x',s.nz(s.rd(s.addr(m)))))
reg({0xA0:'imm',0xA4:'zp',0xB4:'zpx',0xAC:'abs',0xBC:'abx'},lambda s,m: setattr(s,'y',s.nz(s.rd(s.addr(m)))))
reg({0x85:'zp',0x95:'zpx',0x8D:'abs',0x9D:'abx',0x99:'aby',0x81:'izx',0x91:'izy'},lambda s,m: s.wr(s.addr(m),s.a))
reg({0x86:'zp',0x96:'zpy',0x8E:'abs'},lambda s,m: s.wr(s.addr(m),s.x))
reg({0x84:'zp',0x94:'zpx',0x8C:'abs'},lambda s,m: s.wr(s.addr(m),s.y))
reg({0x69:'imm',0x65:'zp',0x75:'zpx',0x6D:'abs',0x7D:'abx',0x79:'aby',0x61:'izx',0x71:'izy'},lambda s,m: s.adc(s.rd(s.addr(m))))
reg({0xE9:'imm',0xE5:'zp',0xF5:'zpx',0xED:'abs',0xFD:'abx',0xF9:'aby',0xE1:'izx',0xF1:'izy'},lambda s,m: s.sbc(s.rd(s.addr(m))))
reg({0x29:'imm',0x25:'zp',0x35:'zpx',0x2D:'abs',0x3D:'abx',0x39:'aby',0x21:'izx',0x31:'izy'},lambda s,m: setattr(s,'a',s.nz(s.a&s.rd(s.addr(m)))))
reg({0x09:'imm',0x05:'zp',0x15:'zpx',0x0D:'abs',0x1D:'abx',0x19:'aby',0x01:'izx',0x11:'izy'},lambda s,m: setattr(s,'a',s.nz(s.a|s.rd(s.addr(m)))))
reg({0x49:'imm',0x45:'zp',0x55:'zpx',0x4D:'abs',0x5D:'abx',0x59:'aby',0x41:'izx',0x51:'izy'},lambda s,m: setattr(s,'a',s.nz(s.a^s.rd(s.addr(m)))))
reg({0xC9:'imm',0xC5:'zp',0xD5:'zpx',0xCD:'abs',0xDD:'abx',0xD9:'aby',0xC1:'izx',0xD1:'izy'},lambda s,m: s.cmp(s.a,s.rd(s.addr(m))))
reg({0xE0:'imm',0xE4:'zp',0xEC:'abs'},lambda s,m: s.cmp(s.x,s.rd(s.addr(m))))
reg({0xC0:'imm',0xC4:'zp',0xCC:'abs'},lambda s,m: s.cmp(s.y,s.rd(s.addr(m))))
def bit(s,m):
    v=s.rd(s.addr(m)); s.z=int((s.a&v)==0); s.n=v>>7; s.v=v>>6&1
reg({0x24:'zp',0x2C:'abs'},bit)
def rmw(fn):
    def f(s,m):
        a=s.addr(m); s.wr(a,fn(s,s.rd(a)))
    return f
def asl(s,v): s.c=v>>7; return s.nz(v<<1)
def lsr(s,v): s.c=v&1; return s.nz(v>>1)
def rol(s,v): c=s.c; s.c=v>>7; return s.nz(v<<1|c)
def ror(s,v): c=s.c; s.c=v&1; return s.nz(v>>1|c<<7)
for fn,acc,ops in [(asl,0x0A,{0x06:'zp',0x16:'zpx',0x0E:'abs',0x1E:'abx'}),(lsr,0x4A,{0x46:'zp',0x56:'zpx',0x4E:'abs',0x5E:'abx'}),
                   (rol,0x2A,{0x26:'zp',0x36:'zpx',0x2E:'abs',0x3E:'abx'}),(ror,0x6A,{0x66:'zp',0x76:'zpx',0x6E:'abs',0x7E:'abx'})]:
    reg(ops,rmw(fn)); OPS[acc]=(lambda fn: lambda s: setattr(s,'a',fn(s,s.a)))(fn)
reg({0xE6:'zp',0xF6:'zpx',0xEE:'abs',0xFE:'abx'},rmw(lambda s,v: s.nz(v+1)))
reg({0xC6:'zp',0xD6:'zpx',0xCE:'abs',0xDE:'abx'},rmw(lambda s,v: s.nz(v-1)))
simple={0xE8:lambda s: setattr(s,'x',s.nz(s.x+1)),0xCA:lambda s: setattr(s,'x',s.nz(s.x-1)),
 0xC8:lambda s: setattr(s,'y',s.nz(s.y+1)),0x88:lambda s: setattr(s,'y',s.nz(s.y-1)),
 0xAA:lambda s: setattr(s,'x',s.nz(s.a)),0xA8:lambda s: setattr(s,'y',s.nz(s.a)),
 0x8A:lambda s: setattr(s,'a',s.nz(s.x)),0x98:lambda s: setattr(s,'a',s.nz(s.y)),
 0xBA:lambda s: setattr(s,'x',s.nz(s.sp)),0x9A:lambda s: setattr(s,'sp',s.x),
 0x18:lambda s: setattr(s,'c',0),0x38:lambda s: setattr(s,'c',1),0x58:lambda s: setattr(s,'i',0),
 0x78:lambda s: setattr(s,'i',1),0xB8:lambda s: setattr(s,'v',0),0xD8:lambda s: setattr(s,'d',0),0xF8:lambda s: setattr(s,'d',1),
 0xEA:lambda s: None,0x48:lambda s: s.push(s.a),0x68:lambda s: setattr(s,'a',s.nz(s.pull())),
 0x08:lambda s: s.push(s.p()),0x28:lambda s: s.setp(s.pull())}
OPS.update(simple)
def br(cond):
    def f(s):
        o=s.fetch()
        if cond(s): s.pc=(s.pc+(o-256 if o>127 else o))&0xFFFF
    return f
OPS.update({0x90:br(lambda s: not s.c),0xB0:br(lambda s: s.c),0xF0:br(lambda s: s.z),0xD0:br(lambda s: not s.z),
            0x30:br(lambda s: s.n),0x10:br(lambda s: not s.n),0x50:br(lambda s: not s.v),0x70:br(lambda s: s.v)})
def jsr(s):
    a=s.w(); r=(s.pc-1)&0xFFFF; s.push(r>>8); s.push(r&0xFF); s.pc=a
def rts(s):
    lo=s.pull(); hi=s.pull(); s.pc=((hi<<8|lo)+1)&0xFFFF
def jmpi(s):
    a=s.w(); s.pc=s.rd(a)|s.rd((a&0xFF00)|((a+1)&0xFF))<<8
OPS.update({0x20:jsr,0x60:rts,0x4C:lambda s: setattr(s,'pc',s.w()),0x6C:jmpi})
