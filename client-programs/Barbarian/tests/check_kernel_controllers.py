"""Compare linked eight-bit polling with the previous sixteen-bit assembly and an independent serial pad."""
from pathlib import Path
import hashlib,json,random
import sfa_avr_model as avr
R=Path(__file__).resolve().parents[1]
class Pad(avr.AVR):
 def io_read(self,p):
  assert p==0
  return self.pin()
 def io_write(self,p,v):raise AssertionError(('Unexpected port write',p,v))
 def pin(self):
  if not self.latched:return 3^self.connected
  if self.bit>=16:return 3^self.connected
  return sum(((~v>>self.bit)&1)<<i for i,v in enumerate(self.buttons))
 def io_bit(self,p,b,value):
  assert p==2 and b in (2,3),'Touched unrelated GPIO'
  op='sbi' if value else 'cbi'
  self.edges.append((self.cycles,b,op))
  if b==2 and op=='sbi':self.latched=True;self.bit=0
  if b==3 and op=='sbi':self.bit+=1
 def before_step(self):
  self.mem[32]=self.pin()
  if self.pc==self.sym['SoftReset']:self.reset=True;return True
  size,op,args,_=self.code[self.pc]
  assert op not in ('cli','sei'),'Polling masked interrupts'
  return False
def load(folder):
 avr.artifact=lambda profile,suffix:folder/('Barbarian'+suffix)
 cpu=Pad('three');cpu.sym={p[-1]:int(p[0],16)&65535 for line in (folder/'Barbarian.sym').read_text().splitlines() if len(p:=line.split())==3}
 # Normalize the implicit LPM spelling to its explicit equivalent for the
 # instruction model; byte length, flash source and cycle cost are identical.
 cpu.code={pc:(size,op,'r0, Z' if op=='lpm' and not args else args,target)
           for pc,(size,op,args,target) in cpu.code.items()}
 cpu.flash[:61440]=avr.rom_path(folder).read_bytes()[512:61952]
 return cpu
old=load(R/'build/pad8-before');new=load(R/'default');rng=random.Random(0x50414438)
def run(cpu,buttons,connected,registers,entry,continued=False):
 cpu.mem[:]=bytes([165])*65536;cpu.mem[34]=8;cpu.r[:]=registers
 cpu.calls=[];cpu.stack=[];cpu.cycles=0;cpu.buttons=buttons;cpu.connected=connected
 if not continued:cpu.bit=0;cpu.latched=False
 cpu.edges=[];cpu.reset=False
 bits=16 if cpu is old else 8
 before_connection=cpu.mem[cpu.sym['joypadsConnectionStatus']] if cpu is old else None
 cpu.run(cpu.sym[entry],-1)
 assert cpu.r[1]==0 and cpu.r[2:18]==registers[2:18] and cpu.r[28:30]==registers[28:30],'ABI'
 assert not cpu.stack and not cpu.calls and cpu.bit==bits,(entry,buttons,cpu.bit,cpu.calls,cpu.stack,cpu.edges)
 words=[int.from_bytes(cpu.mem[cpu.sym[n]:cpu.sym[n]+2],'little') for n in ('joypad1_status_lo','joypad2_status_lo')]
 expected=list(buttons) if cpu is old else [v&255 for v in buttons]
 assert words==expected,(entry,words,expected)
 assert cpu.reset==(15 in expected),'Reset chord'
 if cpu is old:assert cpu.mem[cpu.sym['joypadsConnectionStatus']]==(connected if entry=='ReadControllers' else before_connection)
 assert cpu.mem[34]==8,'Clock/latch or unrelated port bits left changed'
 # Exactly one latch and eight or sixteen complete clocks; no unrelated GPIO edges.
 assert [v[1:] for v in cpu.edges]==[(2,'sbi'),(2,'cbi')]+[(b,op) for _ in range(bits) for b,op in ((3,'cbi'),(3,'sbi'))]
 latch=cpu.edges[1][0]-cpu.edges[0][0];assert latch>=14
 lows=[cpu.edges[3+2*i][0]-cpu.edges[2+2*i][0] for i in range(bits)]
 highs=[cpu.edges[4+2*i][0]-cpu.edges[3+2*i][0] for i in range(bits-1)]
 assert min(lows)>=6 and min(highs)>=24,'Settling time'
 return cpu.cycles+4*(not cpu.reset),min(lows),min(highs),latch
cases=0;before=after=0;reset_cases=0;minimum_low=minimum_high=65535
inputs=[(v|((v*7&15)<<12),((v*257+83)&65535)) for v in range(4096)]
inputs += [(v,w) for b in range(16) for v,w in ((1<<b,0),(0,1<<b),(65535^(1<<b),65535),(65535,65535^(1<<b)))]
inputs += [(15,0),(0,15),(15,15),(0,0),(65535,65535)]
for entry in ('ReadControllers','ReadButtons'):
 for i,buttons in enumerate(inputs):
  registers=[rng.randrange(256) for _ in range(32)];registers[1]=0
  b=run(old,buttons,i%4,registers,entry);a=run(new,buttons,i%4,registers,entry)
  assert a[0]<b[0],('Not faster',entry,buttons,a,b)
  minimum_low=min(minimum_low,a[1]);minimum_high=min(minimum_high,a[2])
  before+=b[0];after+=a[0];cases+=1;reset_cases+=new.reset
# Repeated eight-bit reads must relatch, rather than continue into A/X/shoulders.
for i in range(64):
 registers=[rng.randrange(256) for _ in range(32)];registers[1]=0
 run(new,(rng.randrange(65536),rng.randrange(65536)),3,registers,'ReadControllers',continued=True)
upstream=json.loads((R/'platform/kernel/upstream.json').read_text())
for name,sha in upstream['sha256'].items():
 assert hashlib.sha256((R.parents[1]/'kernel'/name).read_bytes()).hexdigest()==sha,'Shared kernel changed: '+name
 if name not in ('uzeboxCore.c','uzeboxVideoEngineCore.s'):
  assert hashlib.sha256((R/'platform/kernel'/name).read_bytes()).hexdigest()==sha,'Unexpected local kernel change: '+name
assert "KERNEL=ROOT/'platform/kernel'" in (R/'tools/build_sfa.py').read_text()
report=dict(passed=True,cases=cases,rom_sha256=hashlib.sha256((R/'default/BARBARIN.UZE').read_bytes()).hexdigest(),
 baseline_sha256=hashlib.sha256((R/'build/pad8-before/BARBARIA.uze').read_bytes()).hexdigest(),
 controller_bits=8,accumulator_bits=8,ports=2,clock_pulses=8,abi_preserved=True,
 low_bytes_exact=True,high_bytes_cleared=True,connection_probe=False,consecutive_polls=64,reset_chord_exact=True,reset_cases=reset_cases,
 interrupts_unchanged=True,minimum_clock_low_cycles=minimum_low,minimum_clock_high_cycles=minimum_high,
 before_cycles=before,after_cycles=after,shared_kernel_unchanged=True)
(R/'build/pad8-controller-check.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps(report,indent=2))
