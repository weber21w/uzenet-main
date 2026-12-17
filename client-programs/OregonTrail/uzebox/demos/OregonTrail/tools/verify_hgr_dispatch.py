#!/usr/bin/env python3
"""Run linked AVR codelets for every current/next byte and terminal path."""
import argparse,re,subprocess,tempfile
from pathlib import Path
from gen_a2hgr_codelets import pixel_reg,REG
from a2hgr_tool import DAC

def main():
 ap=argparse.ArgumentParser();ap.add_argument('elf',type=Path);args=ap.parse_args()
 symbols={}
 for line in subprocess.check_output(['avr-nm',str(args.elf)],text=True).splitlines():
  v=line.split()
  if len(v)==3:symbols[v[2]]=int(v[0],16)
 with tempfile.TemporaryDirectory() as directory:
  binary=Path(directory)/'image.bin';subprocess.run(['avr-objcopy','-O','binary','-R','.eeprom',str(args.elf),str(binary)],check=True)
  flash=binary.read_bytes()
 instructions={}
 for line in subprocess.check_output(['avr-objdump','-d',str(args.elf)],text=True).splitlines():
  m=re.match(r'^\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*(\w+)\s*(.*)',line)
  if m:
   addr=int(m[1],16);mnemonic=m[3];operands=m[4].split(';')[0].strip()
   instructions[addr]=(mnemonic,[v.strip() for v in operands.split(',')] if operands else [])
 base=symbols['a2hgr_dispatch_bank0'];terminal=symbols['a2hgr_render_end']//2
 ram_base=symbols['a2hgr_lookup']-0x800000
 assert ram_base%256==0 and ram_base+1024<=0x1100
 assert base%2==0 and symbols['a2hgr_dispatch_bank1']==base+512
 table=[[int.from_bytes(flash[base+bank*512+2*raw:base+bank*512+2*raw+2],'little') for raw in range(256)] for bank in (0,1)]
 assert len(set(table[0]+table[1]))==401
 sram={}
 for bank in (0,1):
  for raw,target in enumerate(table[bank]):
   address=ram_base+bank*512+raw
   sram[address]=target&255;sram[address+256]=target>>8
 palette={int(reg[1:]):DAC[name] for name,reg in REG.items()}
 def register(s):return {'ZL':30,'ZH':31}.get(s,int(s[1:]) if s.startswith('r') else -1)
 def run(entry,bank,following,last):
  regs=[0]*32
  for reg,value in palette.items():regs[reg]=value
  regs[8]=terminal&255;regs[9]=terminal>>8;regs[10]=ram_base&255;regs[11]=(ram_base+512*bank)>>8
  regs[18]=255;regs[20]=1 if last else 2;regs[21]=(ram_base>>8)^((ram_base+512)>>8)
  pc=entry*2;t=0;carry=0;zero=False;pixels=[];spi=[]
  for _ in range(40):
   op,v=instructions[pc];nextpc=pc+2
   if op=='out':
    r=register(v[1])
    if r in palette:pixels.append((t,regs[r]))
    else:spi.append(('out',t))
    t+=1
   elif op=='in':regs[register(v[0])]=following;spi.append(('in',t));t+=1
   elif op=='mov':regs[register(v[0])]=regs[register(v[1])];t+=1
   elif op=='movw':
    a,b=map(register,v);regs[a:a+2]=regs[b:b+2];t+=1
   elif op in ('eor','add','adc'):
    a,b=map(register,v)
    if op=='eor':regs[a]^=regs[b]
    else:
     value=regs[a]+regs[b]+(carry if op=='adc' else 0);carry=int(value>255);regs[a]=value&255
    zero=not regs[a];t+=1
   elif op=='lpm':
    z=regs[30]+256*regs[31];regs[register(v[0])]=flash[z]
    if v[1]=='Z+':z+=1;regs[30]=z&255;regs[31]=z>>8
    t+=3
   elif op=='dec':a=register(v[0]);regs[a]=(regs[a]-1)&255;zero=not regs[a];t+=1
   elif op=='inc':a=register(v[0]);regs[a]=(regs[a]+1)&255;zero=not regs[a];t+=1
   elif op=='ld':
    assert v[1]=='Z'
    regs[register(v[0])]=sram[regs[30]+256*regs[31]];t+=2
   elif op=='rjmp':
    word=int.from_bytes(flash[pc:pc+2],'little');k=word&4095
    if k&2048:k-=4096
    nextpc=pc+2+2*k;t+=2
   elif op=='brne':
    if not zero:
     word=int.from_bytes(flash[pc:pc+2],'little');k=(word>>3)&127
     if k&64:k-=128
     nextpc=pc+2+2*k;t+=2
    else:t+=1
   elif op=='ijmp':return t+2,pixels,regs[30]+256*regs[31],spi,regs[11]
   elif op=='nop':t+=1
   else:raise AssertionError((hex(pc),op,v))
   pc=nextpc
  raise AssertionError('linked codelet did not dispatch')
 count=0
 for bank in (0,1):
  for raw in range(256):
   expected=[(4*k,palette[register(pixel_reg(raw,bank,k))]) for k in range(7)]
   for following in range(256):
    for last in (False,True):
     cycles,pixels,target,spi,nextbase=run(table[bank][raw],bank,following,last)
     assert cycles==28 and pixels==expected,(bank,raw,following,last,cycles,pixels)
     assert target==(terminal if last else table[1-bank][following]),(bank,raw,following,last,hex(target))
     assert spi==[('in',1),('out',2)] and nextbase==((ram_base+512*(1-bank))>>8)
     count+=1
 print(f'Linked HGR dispatch: PASS ({count} byte-pair/terminal paths; identical DAC pixels, 28 clocks, SPI phase and targets)')
 print(f'  flash lookup: {base:#06x}; aligned SRAM lookup: {ram_base:#06x}; shared prefixes: 401')
if __name__=='__main__':main()
