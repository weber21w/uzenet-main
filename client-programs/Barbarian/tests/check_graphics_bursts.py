"""Linked graphics bursts with timed SPI and synthetic raster interrupts.

Compare the exact command/payload stream with the previous generic kernel,
independent SRAM/SPI expectations, AVR ABI, transfer completion and CS/busy
ordering. SPI takes 17 clocks to become readable/writable in this model.
Native tests separately exercise actual video/audio interrupts and the device.
"""
from pathlib import Path
import argparse,collections,hashlib,json,random
import sfa_avr_model as avr
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--baseline-dir',type=Path,required=True);a=p.parse_args()
LINE=1820;IRQ=500
DATA=bytes((i*73+(i>>7)*19+41)&255 for i in range(131072))
class Bus(avr.AVR):
 def complete(self):
  if self.pending is not None and self.cycles>=self.pending[0]:
   _,value,action=self.pending;self.received=value
   if action is not None:self.spi[action[0]]=action[1]
   self.pending=None
 def io_read(self,port):
  assert port==46,('Unexpected IO read',port)
  self.complete();assert self.pending is None,('Early SPI read',self.label,self.case,self.cycles,self.pending)
  self.receipts.append(self.cycles);return self.received
 def io_write(self,port,v):
  assert port==46 and self.selected and self.mem[self.sym['walk_busy']]!=0
  self.complete();assert self.pending is None,('SPI collision',self.label,self.case,self.cycles,self.pending)
  self.bytes_out.append(v);self.out_cycles.append(self.cycles)
  if self.header<4:
   if self.header==0:self.command=v;assert v in (2,3)
   else:self.address=((self.address<<8)|v)&131071
   self.header+=1;value=255;action=None
  elif self.command==3:
   value=self.spi[self.address];action=None;self.address=(self.address+1)&131071
  else:
   value=255;action=(self.address,v);self.address=(self.address+1)&131071
  self.pending=(self.cycles+17,value,action)
 def io_bit(self,port,bit,set_bit):
  assert (port,bit)==(2,4)
  assert self.mem[self.sym['walk_busy']]!=0,('Busy not held at CS edge',self.case)
  if not set_bit:
   assert not self.selected;self.selected=True;self.header=0;self.address=0
  else:
   self.complete();assert self.pending is None,('Deselected during transfer',self.label,self.case)
   assert self.selected;self.selected=False
  self.edges.append((self.cycles,set_bit))
 def before_step(self):
  assert self.code[self.pc][1] not in ('cli','sei'),'Burst masked interrupts'
  self.max_call_depth=max(self.max_call_depth,len(self.calls))
  if self.irq:
   while self.cycles>=self.next_irq:
    self.pulse=self.pulse-1 if self.pulse else 252
    if self.pulse==184:
     assert not self.mem[self.sym['walk_busy']],('Raster collision',self.label,self.case)
     self.cycles+=128*LINE;self.pulse=56;self.next_irq+=129*LINE;self.scanouts+=1
    else:self.cycles+=IRQ;self.next_irq+=LINE
   self.mem[self.sym['sync_pulse']]=self.pulse
  return False
def load(folder,label):
 avr.artifact=lambda profile,suffix:folder/('Barbarian'+suffix)
 cpu=Bus('three');cpu.sym=avr.symbols('three');cpu.label=label
 cpu.flash[:61440]=avr.rom_path(folder).read_bytes()[512:61952]
 return cpu
old=load(a.baseline_dir.resolve(),'old');new=load(R/'default','new');rng=random.Random(0x4255525354)
metrics=collections.defaultdict(lambda:dict(cases=0,before_cycles=0,after_cycles=0,before_depth=0,after_depth=0))
cases=0;irq_cases=0;read_periods=set();write_periods=set()
def check(write,n,address,ptr,irq=False,pulse=252,phase=0):
 global cases,irq_cases
 regs=[rng.randrange(256) for _ in range(32)];regs[1]=0
 payload=bytes((i*31+cases*13)&255 for i in range(n));expected_out=[2 if write else 3,address>>16,(address>>8)&255,address&255]+(list(payload) if write else [255]*n)
 group='irq' if irq else 'write' if write else 'read'
 for cpu in (old,new):
  cpu.case=cases;cpu.r[:]=regs;cpu.mem[:]=bytes([165])*65536;cpu.mem[34]|=16
  for name,v in (('walk_ready',int(irq)),('walk_busy',0),('sync_phase',1),('sync_pulse',pulse)):
   cpu.mem[cpu.sym[name]]=v
  if write:cpu.mem[ptr:ptr+n]=payload
  expected_mem=bytearray(cpu.mem);expected_spi=bytearray(DATA)
  if write:
   for i,v in enumerate(payload):expected_spi[(address+i)&131071]=v
  else:expected_mem[ptr:ptr+n]=bytes(DATA[(address+i)&131071] for i in range(n))
  cpu.spi=bytearray(DATA);cpu.cycles=0;cpu.calls=[];cpu.stack=[];cpu.max_call_depth=0
  cpu.pending=None;cpu.received=255;cpu.selected=False;cpu.header=0;cpu.address=0;cpu.command=0
  cpu.bytes_out=[];cpu.out_cycles=[];cpu.receipts=[];cpu.edges=[]
  cpu.irq=irq;cpu.pulse=pulse;cpu.next_irq=LINE-phase;cpu.scanouts=0
  cpu.setword(22,address&65535);cpu.r[24]=address>>16;cpu.setword(20,ptr);cpu.r[18]=n
  cpu.run(cpu.sym['BarbGraphicsWrite' if write else 'BarbGraphicsRead'],-1)
  assert cpu.bytes_out==expected_out,('SPI stream',cpu.label,cases,cpu.bytes_out,expected_out)
  assert not cpu.selected and not cpu.pending and len(cpu.edges)==2
  assert not cpu.mem[cpu.sym['walk_busy']] and cpu.spi==expected_spi
  if irq:expected_mem[cpu.sym['sync_pulse']]=cpu.mem[cpu.sym['sync_pulse']]
  assert cpu.mem==expected_mem,('SRAM',cpu.label,cases)
  assert cpu.r[1]==0 and cpu.r[2:18]==regs[2:18] and cpu.r[28:30]==regs[28:30]
  assert not cpu.calls and not cpu.stack
  assert all(b-a>=(18 if cpu is new else 17) for a,b in zip(cpu.out_cycles,cpu.out_cycles[1:]))
  if not irq and cpu is new:
   assert [b-a for a,b in zip(cpu.out_cycles[:4],cpu.out_cycles[1:4])]==[18]*3
   periods=[b-a for a,b in zip(cpu.out_cycles[4:],cpu.out_cycles[5:])]
   assert all(v==18 for v in periods),(write,n,periods)
   (write_periods if write else read_periods).update(periods)
   assert cpu.out_cycles[4]-cpu.out_cycles[3]==18
  key='before' if cpu is old else 'after';m=metrics[group];m[key+'_cycles']+=cpu.cycles
  m[key+'_depth']=max(m[key+'_depth'],cpu.max_call_depth)
 metrics[group]['cases']+=1;cases+=1;irq_cases+=irq
for write in (False,True):
 for n in range(1,256):
  for bank in (0,1):
   address=(bank<<16)|((0,1,255,256,65520,65535)[n%6]);ptr=0x30f0+(n%33)
   check(write,n,address,ptr)
print('Pure SPI:',cases,'bursts pass',flush=True)
for write in (False,True):
 for n in (1,2,32,63,64,80,96,107,128,255):
  for pulse in (0,55,56,183,184,185,186,187,188,189,190,198,252):
   for phase in (0,900,1790):check(write,n,65520+(n&1)*65536,0x31f3,True,pulse,phase)
assert read_periods=={18} and write_periods=={18}
report=dict(passed=True,cases=cases,irq_cases=irq_cases,metrics=dict(metrics),all_nonzero_u8_lengths=True,
 exact_spi_stream=True,exact_memory=True,abi_preserved=True,minimum_spi_clocks=17,
 read_byte_clocks=18,write_byte_clocks=18,header_byte_clocks=18,no_early_read_write_or_deselect=True,
 no_raster_collisions=True,no_interrupt_masking=True,busy_covers_cs=True,
 note='SPI completion and synthetic 500-cycle HSync/128-line scanouts are modeled. Native tests cover the actual kernel; physical hardware timing is untested.',
 rom_sha256=hashlib.sha256((R/'default/BARBARIN.UZE').read_bytes()).hexdigest(),
 baseline_sha256=hashlib.sha256(avr.rom_path(a.baseline_dir).read_bytes()).hexdigest())
(R/'build/asm-graphics-check.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
