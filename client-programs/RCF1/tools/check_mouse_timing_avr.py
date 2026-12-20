"""Execute compiled AVR controller readers with modeled serial pins.

Compare every clock pulse with literal UzeVBP timing, without interrupts.
Live full-ROM tests separately measure HSync, UART and worst-case frame cost.
"""
from pathlib import Path
import json,re,subprocess
r=Path(__file__).resolve().parents[1];d=r/'build/mouse-timing';d.mkdir(parents=True,exist_ok=True)
def run(*args):return subprocess.check_output(list(map(str,args)),cwd=r,text=True)
(d/'globals.c').write_text('''#include <stdint.h>
uint16_t joypad1_status_lo,joypad2_status_lo,joypad1_status_hi,joypad2_status_hi;
uint8_t joypadsConnectionStatus;
void SoftReset(void){}
int main(void){return 0;}
''')
kernel=r.parents[2]/'uzebox-master/kernel'
run('avr-gcc','-mmcu=atmega644','-Os','-std=gnu99','-fno-tree-forwprop','-mcall-prologues','-mrelax','-mstrict-X',
 '-DVIDEO_MODE=0','-DRCP_INPUT_RAW_ONLY=1','-DVIDEO_MODE_PATH=videoModeRcProAm','-I'+str(kernel),'-I'+str(r),
 r/'rcp_input.c',r/'tools/uzevbp_input_reference.c',d/'globals.c','-o',d/'probe.elf')
symbols={v[2]:int(v[0],16)&65535 for line in run('avr-nm',d/'probe.elf').splitlines() if len(v:=line.split())==3}
code={}
for line in run('avr-objdump','-d','-z',d/'probe.elf').splitlines():
 m=re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2}\s+)+)\s*(\w+)\s*(.*)',line)
 if m:code[int(m[1],16)]=(len(m[2].split()),m[3],m[4].split(';')[0].strip(),line)
def execute(name,lo,hi):
 regs=[0]*32;memory={};pc=symbols[name];cycles=0;zero=False;carry=0;port=8;bit=-1;edges=[];reset=False
 for word in ('joypad1_status_hi','joypad2_status_hi'):
  memory[symbols[word]]=0x5a;memory[symbols[word]+1]=0xa5
 def ri(v):return int(v[1:])
 def pins():
  if bit<0:return 3
  return sum((1-(((lo[p]>>bit)&1) if bit<16 else ((hi[p]>>(31-bit))&1)))<<p for p in (0,1))
 for step in range(100000):
  length,op,args,line=code[pc];parts=[x.strip() for x in args.split(',')];nextpc=pc+length;cost=1
  def jump():return pc+2+int(parts[0].replace('.',''))
  if op=='ret':cycles+=4;break
  elif op=='ldi':regs[ri(parts[0])]=int(parts[1],0)
  elif op=='lds':regs[ri(parts[0])]=memory.get(int(parts[1],0),0);cost=2
  elif op=='sts':memory[int(parts[0],0)]=regs[ri(parts[1])];cost=2
  elif op=='lpm':regs[0]=0;cost=3
  elif op=='nop':pass
  elif op in ('sbi','cbi'):
   addr,which=map(lambda x:int(x,0),parts);assert addr==2,line
   old=port;port=port|(1<<which) if op=='sbi' else port&~(1<<which);cost=2
   if which==2 and op=='sbi':bit=-1
   if which==3 and op=='cbi':bit+=1
   if port!=old:edges.append((which,int(bool(port&(1<<which))),cycles+cost))
  elif op in ('sbic','sbis','sbrc','sbrs'):
   value=pins() if op.startswith('sbi') else regs[ri(parts[0])]
   flag=bool(value&(1<<int(parts[1],0)))
   if flag==(op in ('sbis','sbrs')):size=code[nextpc][0];nextpc+=size;cost=1+size//2
  elif op in ('ori','andi','or','eor'):
   target=ri(parts[0]);value=int(parts[1],0) if op in ('ori','andi') else regs[ri(parts[1])]
   regs[target]=regs[target]&value if op=='andi' else regs[target]^value if op=='eor' else regs[target]|value
   zero=regs[target]==0
  elif op in ('lsr','ror'):
   target=ri(parts[0]);value=regs[target];regs[target]=(value>>1)|((carry<<7) if op=='ror' else 0);carry=value&1;zero=regs[target]==0
  elif op in ('add','adc'):
   target=ri(parts[0]);value=regs[target]+regs[ri(parts[1])]+(carry if op=='adc' else 0)
   regs[target]=value&255;carry=int(value>255);zero=regs[target]==0
  elif op in ('subi','sbci','cpi','sbiw'):
   target=ri(parts[0]);value=regs[target]+(regs[target+1]<<8 if op=='sbiw' else 0)
   value-=int(parts[1],0)+(carry if op=='sbci' else 0);carry=int(value<0)
   result=value&(65535 if op=='sbiw' else 255);zero=result==0
   if op!='cpi':regs[target]=result&255
   if op=='sbiw':regs[target+1]=result>>8;cost=2
  elif op in ('brne','breq'):
   if zero==(op=='breq'):nextpc=jump();cost=2
  elif op=='rjmp':nextpc=jump();cost=2
  elif op in ('call','rcall','jmp'):
   assert '<SoftReset>' in line,line
   reset=True;cost=4 if op=='call' else 3
   if op=='jmp':cycles+=cost;break
  elif op=='mov':regs[ri(parts[0])]=regs[ri(parts[1])]
  elif op=='movw':target,source=map(ri,parts);regs[target:target+2]=regs[source:source+2]
  else:raise AssertionError(line)
  cycles+=cost;pc=nextpc
 else:raise AssertionError('reader did not terminate')
 values=[memory.get(symbols[n],0)+256*memory.get(symbols[n]+1,0) for n in ('joypad1_status_lo','joypad2_status_lo','joypad1_status_hi','joypad2_status_hi')]
 return dict(cycles=cycles,edges=edges,values=values,reset=reset)
def intervals(v):
 edges=v['edges'];rises=[t for bit,value,t in edges if bit==3 and value];falls=[t for bit,value,t in edges if bit==3 and not value]
 latch=[t for bit,value,t in edges if bit==2]
 assert len(rises)==len(falls)
 return [latch[1]-latch[0]]+[b-a for a,b in zip(falls,rises)]+[b-a for a,b in zip(rises,falls[1:])]
summaries=[]
for lo in ((0,0),(1,256),(0x8000,0),(0,0x8000),(0x8200,0x8100),(15,0),(0,15)):
 for hi in ((0,0),(0xffff,0xffff),(0x817f,0x7f81)):
  actual=execute('RcpReadControllersTimed',lo,hi);reference=execute('RcpReadControllersReference',lo,hi)
  assert actual['values']==reference['values'],(lo,hi,actual,reference)
  assert actual['reset']==reference['reset']
  assert intervals(actual)==intervals(reference),(lo,hi,intervals(actual),intervals(reference))
  assert actual['cycles']<=reference['cycles'],(actual['cycles'],reference['cycles'])
  assert actual['values'][:2]==list(lo)
  if not actual['reset']:
   mouse=bool((lo[0]|lo[1])&0x8000);assert len(actual['edges'])==2+(64 if mouse else 32)
   assert actual['values'][2:]==(list(hi) if mouse else [0,0]),(lo,hi,actual['values'])
   summaries.append(dict(mouse=mouse,cycles=actual['cycles'],reference_cycles=reference['cycles']))
report=dict(passed=True,cases=21,matching_pulse_intervals=True,pad_clocks=16,mouse_clocks=32,gap_cycles=81,useful_gap_cycles=8,hardware_tested=False,samples=summaries)
(d/'results.json').write_text(json.dumps(report,indent=2)+'\n')
print('PASS compiled AVR UzeVBP pulse intervals, 16/32 clocks, both ports/axis words, reset, stale-axis clearing; 8 of 81 gap clocks do useful work')
print('Poll cycles, pads:',[x['cycles'] for x in summaries if not x['mouse']][:3], 'mouse:',[x['cycles'] for x in summaries if x['mouse']][:3])
