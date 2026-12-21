"""Execute the linked UART slot's AVR instructions and count every path (WSL)."""
from pathlib import Path
import re
import subprocess

ROOT=Path(__file__).resolve().parents[1]
elf=ROOT/'default/Barbarian.elf'
symbols={p[-1]:int(p[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(p:=line.split())==3}
instructions={}
for line in subprocess.check_output(['avr-objdump','-d',str(elf)],text=True).splitlines():
    m=re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*([a-z]+)\s*(.*)',line)
    if m:
        address,raw,op,args=m.groups()
        instructions[int(address,16)]=(len(raw.split()),op,args.split(';')[0].strip(),args)

def execute(start,end,mem,r):
    stack=[];cycles=0;z=c=False;sync=[]
    pc=start
    while pc!=end:
        size,op,args,full=instructions[pc];nextpc=pc+size
        operands=[v.strip() for v in args.split(',')]
        reg=lambda v:int(v[1:])
        value=lambda v:int(v,0)
        cost=1
        if op=='push':stack.append(r[reg(operands[0])]);cost=2
        elif op=='pop':r[reg(operands[0])]=stack.pop();cost=2
        elif op=='lds':r[reg(operands[0])]=mem.get(value(operands[1]),0);cost=2
        elif op=='sts':mem[value(operands[0])]=r[reg(operands[1])];cost=2
        elif op=='ldi':r[reg(operands[0])]=value(operands[1])
        elif op=='mov':r[reg(operands[0])]=r[reg(operands[1])]
        elif op in ('andi','inc','dec','eor','add','adc','sub','cp'):
            a=reg(operands[0]);v=r[a]
            b=value(operands[1]) if op=='andi' else r[reg(operands[1])] if len(operands)>1 else 1
            if op=='andi':v&=b
            elif op=='eor':v^=b
            elif op=='inc':v+=1
            elif op=='dec':v-=1
            elif op in ('add','adc'):v+=b+(c if op=='adc' else 0);c=v>255
            else:v-=b;c=v<0
            z=(v&255)==0
            if op!='cp':r[a]=v&255
        elif op in ('brne','breq','brcs'):
            taken=(not z) if op=='brne' else z if op=='breq' else c
            if taken:nextpc=int(re.search(r'; 0x([0-9a-f]+)',full)[1],16);cost=2
        elif op=='rjmp':nextpc=int(re.search(r'; 0x([0-9a-f]+)',full)[1],16);cost=2
        elif op in ('sbrs','sbrc'):
            if bool(r[reg(operands[0])]&(1<<value(operands[1])))==(op=='sbrs'):
                skip=instructions[nextpc][0];nextpc+=skip;cost=1+skip//2
        elif op=='st':mem[r[30]|r[31]<<8]=r[reg(operands[1])];cost=2
        elif op=='ld':r[reg(operands[0])]=mem.get(r[30]|r[31]<<8,0);cost=2
        elif op=='lpm':r[reg(operands[0])]=0;cost=3
        elif op=='cbi':cost=2
        elif op=='sbi':sync.append(cycles+2);cost=2
        elif op=='ret':nextpc=end;cost=4
        elif op!='nop':raise AssertionError((pc,op,args))
        cycles+=cost;pc=nextpc
        assert cycles<300,(start,cycles)
    assert not stack
    return cycles,sync

base=symbols['un_uart']&65535
count=0
for status in (0,128,128|16,128|8,128|4):
 for head in range(32):
  for tail in range(32):
   for ready,queued in ((0,0),(0,1),(32,0),(32,1)):
    mem={0xc0:status|ready,0xc6:0xa5,base+42:head,base+43:tail,
         base+37:15,base+35:1,base+34:6,base+44:queued,base+45:0,base+78:0x5a}
    r=[0]*32;r[16]=0x63;r[17]=0x72;stack=[];cycles=0;z=c=False
    cycles,_=execute(symbols['barb_uart_begin'],symbols['barb_uart_end'],mem,r)
    assert cycles==86,(status,head,tail,ready,queued,cycles)
    assert (r[16],r[17])==(0x63,0x72)
    if status:
        if status!=128 or ((head+1)&31)==tail:
            assert mem[base+34]==7 and mem[base+35]==0
        else:
            assert mem[base+42]==((head+1)&31) and mem[base+46+head]==0xa5
            assert mem[base+35]==int(((tail-head-2)&31)>15)
    assert mem[base+45]==int(bool(ready and queued))
    count+=1
print(f'UART: {count} linked AVR paths, exactly 86 cycles each; audio + UART = 230/234 HSync cycles')

for tail in range(256):
 for available in (0,1,128,224):
  for phase in (0,1,2):
   r=[0]*32;r[30]=phase;r[16]=0x63;r[17]=0x72;r[18]=0x81
   mem={symbols['barbPcmHead']&65535:(tail+available)&255,
        symbols['barbPcmTail']&65535:tail,
        (symbols['barbPcmBuffer']&65535)+tail:0x53,0xc0:0,base+44:0,base+45:0}
   cycles,sync=execute(symbols['update_sound'],-1,mem,r)
   assert cycles==(230 if phase else 229),(tail,available,phase,cycles)
   assert sync==([129] if phase==2 else [61] if phase==1 else []),(phase,sync)
   assert mem[0xb3]==(0x53 if available else 128)
   assert mem[symbols['barbPcmTail']&65535]==((tail+bool(available))&255)
   assert (r[16],r[17],r[18])==(0x63,0x72,0x81)
print('PCM: 3072 full mixer paths; FIFO wrap/underrun silence, stock sync at cycle 129, HSync return at cycle 230')
