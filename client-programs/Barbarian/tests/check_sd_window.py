"""Execute linked SD reads with timed SPI, token delays and raster contention.

The command and audio callbacks are ABI-clobbering stubs. Real linked admission,
token cutoff, byte loops, retry and cleanup run with synthetic 500-cycle HSync
interrupts and 128-line scanout stalls. Native tests exercise the real kernel.
"""
from pathlib import Path
import argparse,hashlib,json,random
import sfa_avr_model as avr
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--baseline-dir',type=Path,required=True);a=p.parse_args()
LINE=1820;IRQ=500
class Disk(avr.AVR):
 def push_byte(self,v):self.mem[self.sp]=v;self.sp-=1
 def pop_byte(self):self.sp+=1;return self.mem[self.sp]
 def io_read(self,port):
  if port==61:return self.sp&255
  if port==62:return self.sp>>8
  if port==63:return 128
  if port==45:return 128 if self.cycles-self.spi_at>=17 else 0
  if port==46:
   assert self.cycles-self.spi_at>=17,('Early SPI data read',self.label,self.case)
   if self.kind=='token':self.token_receipts.append(self.pulse)
   return self.pending
  raise AssertionError(('Unexpected IO read',port))
 def io_write(self,port,v):
  if port==61:self.sp=(self.sp&65280)|v;return
  if port==62:self.sp=(self.sp&255)|(v<<8);return
  if port==63:return
  assert port==46,('Unexpected IO write',port)
  self.spi_at=self.cycles;self.kind='dummy';self.pending=255
  if not self.selected:return
  if not self.token_sent:
   if self.cycles>=self.token_ready:
    self.token_sent=True;self.pending=254;self.kind='token'
   return
  self.pending=(self.data_at*73+11)&255;self.data_at+=1
 def io_bit(self,port,bit,set_bit):
  assert (port,bit)==(11,6)
  if set_bit:
   if self.selected and self.data_at:
    assert self.data_at==514,('Incomplete sector',self.case,self.data_at)
    self.completed+=1
    assert self.token_receipts and not 61<=self.token_receipts[-1]<=197
   self.selected=False
 def before_step(self):
  while self.cycles>=self.next_irq:
   self.pulse=self.pulse-1 if self.pulse else 252
   if self.pulse==184:
    assert not self.mem[self.sym['walk_busy']],('Raster collision',self.label,self.case,self.data_at)
    self.cycles+=128*LINE;self.pulse=56;self.next_irq+=129*LINE;self.scanouts+=1
   else:self.cycles+=IRQ;self.next_irq+=LINE
  self.mem[self.sym['sync_phase']]=1;self.mem[self.sym['sync_pulse']]=self.pulse
  if self.pc not in (self.sym['send_cmd'],self.sym['AudioRefill']):return False
  if self.pc==self.sym['send_cmd']:
   assert self.r[24]==81 and self.mem[self.sym['walk_busy']]==1
   lba=self.word(20)|(self.word(22)<<16);assert lba==self.expected_lba
   self.attempts+=1;self.cycles+=600
   self.selected=True;self.mem[43]&=~64;self.token_sent=False;self.data_at=0
   self.token_ready=self.cycles+self.delay
   result=1 if self.attempts<=self.command_failures else 0
  else:
   assert not self.mem[self.sym['walk_busy']];self.refills+=1;result=173
  for reg in list(range(18,28))+[30,31]:self.r[reg]=(reg*31+7)&255
  self.r[24]=result;self.r[0]=173;self.r[1]=0;self.c=1;self.z=0;self.t=1;self.s=0
  self.pc=self.calls.pop();self.cycles+=4;return False
def load(folder,label):
 avr.artifact=lambda profile,suffix:folder/('Barbarian'+suffix)
 cpu=Disk('three');cpu.sym=avr.symbols('three');cpu.label=label;return cpu
old=load(a.baseline_dir.resolve(),'before');new=load(R/'default','after');rng=random.Random(0x53444744)
payload=bytes((i*73+11)&255 for i in range(512))
metrics={k:dict(cases=0,cycles=0,attempts=0,scanouts=0,completed_sectors=0) for k in ('before','after')}
cases=[]
for pulse in (0,55,56,60,61,183,184,185,196,197,198,199,200,208,218,219,220,252):
 for phase in (0,900,1790):
  for offset,count in ((0,512),(0,96),(511,1)):
   cases.append((pulse,phase,offset,count,0,0))
for pulse in (55,198,199,200,218,219,252):
 for delay in (LINE,3*LINE,16*LINE):
  for offset,count in ((0,128),(179,32),(480,32)):
   cases.append((pulse,1790,offset,count,delay,0))
for failures in (1,7,8):cases.append((200,900,0,96,0,failures))
for case,(pulse,phase,offset,count,delay,failures) in enumerate(cases):
 regs=[rng.randrange(256) for _ in range(32)];regs[1]=0
 for cpu in (old,new):
  cpu.case=case;cpu.r[:]=regs;cpu.mem[:]=bytes([165])*65536
  cpu.mem[cpu.sym['CardType']]=8;cpu.mem[cpu.sym['walk_ready']]=1;cpu.mem[cpu.sym['walk_busy']]=0
  cpu.cycles=0;cpu.calls=[];cpu.stack=[];cpu.sp=4351;cpu.next_irq=LINE-phase;cpu.pulse=pulse
  cpu.spi_at=-100;cpu.pending=255;cpu.kind='dummy';cpu.selected=False
  cpu.delay=delay;cpu.expected_lba=291;cpu.command_failures=failures
  cpu.attempts=cpu.refills=cpu.completed=cpu.scanouts=0;cpu.data_at=0;cpu.token_receipts=[]
  dest=0x30f3;cpu.mem[dest-1:dest+count+1]=bytes([165])*(count+2)
  cpu.setword(24,dest);cpu.setword(20,291);cpu.setword(22,0);cpu.setword(18,offset);cpu.setword(16,count)
  saved=cpu.r[:];cpu.run(cpu.sym['disk_readp'],-1)
  assert cpu.r[2:18]==saved[2:18] and cpu.r[28:30]==saved[28:30] and cpu.r[1]==0,('ABI',case,cpu.label)
  assert cpu.sp==4351 and not cpu.calls and not cpu.stack and not cpu.selected
  success=failures<8;assert cpu.r[24]==int(not success)
  assert cpu.mem[dest:dest+count]==(payload[offset:offset+count] if success else bytes([165])*count)
  assert cpu.mem[dest-1]==cpu.mem[dest+count]==165 and not cpu.mem[cpu.sym['walk_busy']]
  assert cpu.completed==int(success) and cpu.refills==cpu.attempts<=8
  m=metrics[cpu.label];m['cases']+=1;m['cycles']+=cpu.cycles;m['attempts']+=cpu.attempts
  m['scanouts']+=cpu.scanouts;m['completed_sectors']+=cpu.completed
class Admission(avr.AVR):
 def push_byte(self,v):self.mem[self.sp]=v;self.sp-=1
 def pop_byte(self):self.sp+=1;return self.mem[self.sp]
 def io_read(self,port):
  assert port in (61,62,63)
  return self.sp&255 if port==61 else self.sp>>8 if port==62 else 128
 def io_write(self,port,v):
  assert port in (61,62,63)
  if port==61:self.sp=(self.sp&65280)|v
  elif port==62:self.sp=(self.sp&255)|(v<<8)
 def before_step(self):
  if self.pc==self.wait:self.argument=self.word(24);return True
  return False
admission_cases=0
for folder,expected in ((a.baseline_dir.resolve(),2048),(R/'default',768)):
 avr.artifact=lambda profile,suffix:folder/('Barbarian'+suffix)
 cpu=Admission('three');symbols=avr.symbols('three');cpu.wait=symbols['AudioBusWait']
 for dest in (0,1,255,256,65280):
  for count in (1,32,96,128,512):
   for offset in (0,512-count):
    cpu.mem[:]=bytes(65536);cpu.r[:]=[0]*32;cpu.mem[symbols['CardType']]=8
    cpu.sp=4351;cpu.cycles=0;cpu.calls=[];cpu.stack=[];cpu.argument=None
    for reg,val in ((24,dest),(20,291),(22,0),(18,offset),(16,count)):cpu.setword(reg,val)
    cpu.run(symbols['disk_readp'],-1)
    assert cpu.argument==(expected if dest else 2048)
    admission_cases+=1
report=dict(passed=True,cases=len(cases),admission_cases=admission_cases,null_forwarding_guard_unchanged=True,
 rom_sha256=hashlib.sha256((R/'default/BARBARIN.UZE').read_bytes()).hexdigest(),
 baseline_sha256=hashlib.sha256((a.baseline_dir/'BARBARIA.uze').read_bytes()).hexdigest(),metrics=metrics,
 exact_payload=True,full_sector_drain=True,no_raster_collisions=True,abi_preserved=True,
 command_errors=True,late_tokens=True,spi_completion_cycles=17,synthetic_hsync_cycles=IRQ,
 source_note='Buffered reads only; null-buffer forwarding retains the old 2048 guard. Real IRQ/SD behavior is covered separately by native tests.')
(R/'build/sd-window-check.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
