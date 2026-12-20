"""Interpret the decoder's actual AVR instructions against all golden frames."""
import re,shutil,subprocess
from pathlib import Path

def decode_flash_frame(packed):
    root=Path(__file__).resolve().parents[1]
    source=(root/'rcproam_car_blit.s').read_text().split('RcpExpandCar3:',1)[1]
    source=re.sub(r'/\*.*?\*/','',source,flags=re.S)
    source=source.split('.size RcpExpandCar3',1)[0]
    source=subprocess.check_output([shutil.which('gcc'),'-E','-P','-x','c','-DRCP_VM_ASM_BUILDERS=1','-'],input=source,text=True)
    source=re.sub(r'\.rept\s+(\d+)\s*\n(.*?)\.endr',lambda m:m[2]*int(m[1]),source,flags=re.S)
    instructions=[];labels={}
    for line in source.splitlines():
        line=line.strip()
        if not line:continue
        if line.endswith(':'):labels[line[:-1]]=len(instructions)
        else:instructions.append(line.split(None,1))
    regs=[0]*32;regs[24:26]=[0,8];regs[22:24]=[0,16]
    def ri(n):return {'XL':26,'XH':27,'ZL':30,'ZH':31}.get(n,int(n[1:]) if n.startswith('r') else None)
    def ptr(n):return regs[n]+256*regs[n+1]
    def setptr(n,v):regs[n]=v&255;regs[n+1]=(v>>8)&255
    memory={};t=0;zero=False;carry=0;pc=0
    while True:
        op,*rest=instructions[pc];args=[a.strip() for a in rest[0].split(',')] if rest else [];pc+=1
        if op=='ret':break
        if op=='sbrc':
            if not (regs[ri(args[0])]&(1<<int(args[1]))):pc+=1
        elif op=='rjmp':pc=labels[args[0]]
        elif op=='ld':regs[ri(args[0])]=memory[ptr(30)];setptr(30,ptr(30)+1)
        elif op in ('sub','sbc'):
            d,src=map(ri,args);n=regs[d]-regs[src]-(carry if op=='sbc' else 0);regs[d]=n&255;carry=int(n<0)
        elif op=='subi':
            d=ri(args[0]);n=regs[d]-int(args[1],0);regs[d]=n&255;carry=int(n<0);zero=regs[d]==0
        elif op=='inc':
            i=ri(args[0]);regs[i]=(regs[i]+1)&255;zero=regs[i]==0
        elif op=='tst':zero=regs[ri(args[0])]==0
        elif op=='nop':pass
        elif op=='movw':d,s=map(ri,args);regs[d:d+2]=regs[s:s+2]
        elif op=='mov':regs[ri(args[0])]=regs[ri(args[1])]
        elif op=='ldi':regs[ri(args[0])]=int(args[1],0)
        elif op=='lpm':regs[ri(args[0])]=packed[ptr(30)-4096];setptr(30,ptr(30)+1)
        elif op=='st':memory[ptr(26)]=regs[ri(args[1])];setptr(26,ptr(26)+1)
        elif op=='andi':regs[ri(args[0])]&=int(args[1],0)
        elif op=='or':regs[ri(args[0])]|=regs[ri(args[1])]
        elif op=='lsr':regs[ri(args[0])]>>=1
        elif op=='lsl':regs[ri(args[0])]=(regs[ri(args[0])]<<1)&255
        elif op=='swap':i=ri(args[0]);v=regs[i];regs[i]=((v<<4)|(v>>4))&255
        elif op=='bst':t=(regs[ri(args[0])]>>int(args[1]))&1
        elif op=='bld':i=ri(args[0]);b=int(args[1]);regs[i]=(regs[i]&~(1<<b))|(t<<b)
        elif op=='dec':i=ri(args[0]);regs[i]=(regs[i]-1)&255;zero=regs[i]==0
        elif op=='brne':
            if not zero:pc=labels[args[0]]
        elif op=='breq':
            if zero:pc=labels[args[0]]
        else:raise AssertionError(op)
    assert ptr(26)==0x880 and ptr(30)==0x1000+len(packed)
    return bytes(memory[i] for i in range(0x800,0x880))
