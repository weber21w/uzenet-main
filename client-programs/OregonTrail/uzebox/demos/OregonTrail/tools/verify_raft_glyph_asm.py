#!/usr/bin/env python3
"""Execute linked glyph AVR instructions, including SPI protocol and delays."""
import argparse,hashlib,json,random,re,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('elf',type=Path);args=ap.parse_args();symbols={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm',str(args.elf)],text=True).splitlines()if len(v:=line.split())==3};instructions={}
 for line in subprocess.check_output(['avr-objdump','-d',str(args.elf)],text=True).splitlines():
  m=re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*(\w+)\s*(.*)',line)
  if m:
   rest=m[4];target=re.search(r';\s*0x([0-9a-f]+)',rest);v=[x.strip()for x in rest.split(';')[0].split(',') if x.strip()];instructions[int(m[1],16)]=(m[3],v,int(target[1],16)if target else None,len(m[2].split()))
 def reg(n):return {'X':26,'Y':28,'Z':30}.get(n,int(n[1:])if n.startswith('r')else-1)
 def imm(n):return int(n,0)
 gen=random.Random(0x8151);minimum=100000;maximum=0;gap_min=100000;cases=0
 def run(phase,advance,glyph,address):
  nonlocal minimum,maximum,gap_min,cases
  regs=[gen.randrange(256)for _ in range(32)];regs[1]=0;initial=regs[:];ram={0x300+i:v for i,v in enumerate(glyph)};keep={}
  for row in range(len(glyph)):
   for j in (0,1):keep[address+40*row+j]=gen.randrange(256)
  memory=keep.copy();mask=((1<<advance)-1)<<phase;regs[24]=address&255;regs[25]=address>>8;regs[22]=mask&255;regs[23]=mask>>8;regs[20]=phase;regs[18]=0;regs[19]=3;regs[16]=len(glyph);initial[16]=len(glyph)
  expected=keep.copy()
  for i,g in enumerate(glyph):
   bits=g<<phase;a=address+40*i;expected[a]=(keep[a]&~(mask&127))|(bits&127);expected[a+1]=(keep[a+1]&~((mask>>7)&127))|((bits>>7)&127)
  pc=symbols['OregonRaftPaintGlyphRows'];t=0;zero=0;carry=0;saved=[];calls=[];selected=False;bus=[];response=0;last=None;spiaddr=0
  for _ in range(10000):
   op,v,target,size=instructions[pc];n=pc+size
   if op=='ret':
    t+=4
    if not calls:break
    n=calls.pop()
   elif op=='rcall':calls.append(n);n=target;t+=3
   elif op=='rjmp':n=target;t+=2
   elif op in ('breq','brne'):
    take=zero if op=='breq'else not zero
    if take:n=target;t+=2
    else:t+=1
   elif op=='sbrc':
    if not(regs[reg(v[0])]&(1<<imm(v[1]))):n+=instructions[n][3];t+=2
    else:t+=1
   elif op=='push':saved.append(regs[reg(v[0])]);t+=2
   elif op=='pop':regs[reg(v[0])]=saved.pop();t+=2
   elif op=='movw':a,b=map(reg,v);regs[a:a+2]=regs[b:b+2];t+=1
   elif op=='mov':regs[reg(v[0])]=regs[reg(v[1])];t+=1
   elif op=='ldi':regs[reg(v[0])]=imm(v[1]);t+=1
   elif op=='ld':assert v[1]=='Z+';a=regs[30]+256*regs[31];regs[reg(v[0])]=ram[a];a+=1;regs[30]=a&255;regs[31]=a>>8;t+=2
   elif op in ('and','or','eor','add','adc'):
    a,b=map(reg,v)
    if op=='and':regs[a]&=regs[b]
    elif op=='or':regs[a]|=regs[b]
    elif op=='eor':regs[a]^=regs[b]
    else:value=regs[a]+regs[b]+(carry if op=='adc'else 0);carry=int(value>255);regs[a]=value&255
    zero=not regs[a];t+=1
   elif op in ('andi','ori'):
    a=reg(v[0]);value=imm(v[1]);regs[a]=regs[a]&value if op=='andi'else regs[a]|value;zero=not regs[a];t+=1
   elif op=='com':a=reg(v[0]);regs[a]^=255;zero=not regs[a];carry=1;t+=1
   elif op=='dec':a=reg(v[0]);regs[a]=(regs[a]-1)&255;zero=not regs[a];t+=1
   elif op=='adiw':a=reg(v[0]);value=regs[a]+256*regs[a+1]+imm(v[1]);regs[a]=value&255;regs[a+1]=(value>>8)&255;zero=not(value&65535);carry=int(value>65535);t+=2
   elif op in ('cbi','sbi'):
    assert imm(v[0])==2 and imm(v[1])==4
    if op=='cbi':assert not selected;selected=True;bus=[];last=None
    else:assert selected and (last is None or t-last>=18);selected=False
    t+=2
   elif op=='out':
    assert selected and imm(v[0])==0x2e
    if last is not None:gap_min=min(gap_min,t-last);assert t-last>=18
    last=t;value=regs[reg(v[1])];bus.append(value)
    if len(bus)==4:spiaddr=(bus[1]<<16)|(bus[2]<<8)|bus[3];assert bus[1]==0
    elif len(bus)>4:
     if bus[0]==3:response=memory[spiaddr]
     else:assert bus[0]==2;memory[spiaddr]=value
     spiaddr+=1
    t+=1
   elif op=='in':assert selected and imm(v[1])==0x2e and t-last>=18;regs[reg(v[0])]=response;t+=1
   elif op=='nop':t+=1
   else:raise AssertionError((hex(pc),op,v))
   pc=n
  else:raise AssertionError('glyph routine did not return')
  assert memory==expected,(phase,advance,glyph,memory,expected)
  assert not saved and not calls and not selected and regs[1]==0
  assert all(regs[i]==initial[i] for i in list(range(2,18))+[28,29]),'AVR call-saved registers changed'
  minimum=min(minimum,t);maximum=max(maximum,t);cases+=1
 for phase in range(7):
  for advance in range(1,9):
   for glyph in range(256):run(phase,advance,[glyph],0x120)
 for n in range(9):
  for _ in range(64):run(gen.randrange(7),gen.randrange(1,9),[gen.randrange(256)for _ in range(n)],gen.randrange(0,65000))
 report=dict(status='PASS',elf_sha256=hashlib.sha256(args.elf.read_bytes()).hexdigest(),linked_instruction_cases=cases,all_shifts=7,all_widths=8,all_single_row_bitmap_bytes=256,row_counts=list(range(9)),minimum_spi_gap_avr_clocks=gap_min,minimum_routine_cycles=minimum,maximum_routine_cycles=maximum,avr_call_saved_registers_preserved=True,scope='Actual linked AVR glyph instruction execution with bank0 SPI read/modify/write protocol, source/destination masks, phase-bit preservation, zero/multiple rows and minimum byte spacing. Emulator dialog checks independently exercise the hardware model and video interrupt boundary.')
 (ROOT/'tests/results/raft_glyph_asm_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
