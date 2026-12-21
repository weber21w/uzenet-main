"""Exercise the linked AVR snapshot transfers, including wrapped frame IDs."""
from pathlib import Path
import hashlib,json,random
import sfa_avr_model as avr
R=Path(__file__).resolve().parents[1];O=R/'default'
avr.artifact=lambda profile,suffix:O/('Barbarian'+suffix)
sym=avr.symbols('three')
class Snapshot(avr.AVR):
 def io_read(self,p):
  assert p in (61,62,63)
  return self.sp&255 if p==61 else self.sp>>8 if p==62 else 128
 def io_write(self,p,v):
  assert p in (61,62,63)
  if p==61:self.sp=(self.sp&65280)|v
  elif p==62:self.sp=(self.sp&255)|(v<<8)
 def push_byte(self,v):self.mem[self.sp]=v;self.sp-=1
 def pop_byte(self):self.sp+=1;return self.mem[self.sp]
 def before_step(self):
  if self.pc not in (sym['AudioBusWait'],sym['BarbarianSpiReadBytes'],sym['BarbarianSpiWriteBytes']):return False
  if self.pc==sym['AudioBusWait']:assert self.word(24)==32
  else:
   at=self.word(22)|(self.word(24)<<16);dest=self.word(20);n=self.r[18]
   assert 0<n<=32 and self.slot<=at and at+n<=self.slot+139,(at,n)
   if self.pc==sym['BarbarianSpiReadBytes']:self.mem[dest:dest+n]=self.spi[at:at+n]
   else:self.spi[at:at+n]=self.mem[dest:dest+n]
   self.transfers.append((at,n))
  # External calls may clobber every caller-saved register and flags.
  for reg in list(range(18,28))+[30,31]:self.r[reg]=(reg*19+len(self.transfers)*7)&255
  self.r[0]=173;self.r[1]=0;self.c=1;self.z=0;self.s=0;self.t=1
  self.pc=self.calls.pop();return False
cpu=Snapshot('three');cpu.spi=bytearray([165])*131072;rng=random.Random(0x52455041)
def put(name,data):
 at=sym[name];cpu.mem[at:at+len(data)]=data
def call(frame,restore):
 cpu.r[:]=[rng.randrange(256) for _ in range(32)];cpu.r[1]=0
 cpu.r[24]=frame;cpu.r[22]=restore;saved=cpu.r[:]
 cpu.sp=4351;cpu.calls=[];cpu.stack=[];cpu.transfers=[];cpu.slot=129024+(frame&7)*256
 cpu.run(sym['BarbarianNetworkSnapshot'],-1)
 assert cpu.sp==4351 and cpu.r[1]==0 and cpu.r[2:18]==saved[2:18] and cpu.r[28:30]==saved[28:30]
 assert sum(n for at,n in cpu.transfers)==139
for frame in range(256):
 core=bytes(rng.randrange(256) for _ in range(133));scene=bytes([rng.randrange(7)])
 blade=bytes(rng.randrange(4) for _ in range(2));pause=bytes(rng.randrange(256) for _ in range(3))
 for name,data in (('barb',core),('barbPauseScene',scene),('bladeLevel',blade),('barbPauseState',pause+b'\x79')):put(name,data)
 call(frame,0);assert cpu.spi[cpu.slot:cpu.slot+139]==core+scene+blade+pause
 assert cpu.spi[cpu.slot+139:cpu.slot+256]==bytes([165])*117
 for name,n in (('barb',133),('barbPauseScene',1),('bladeLevel',2),('barbPauseState',4)):put(name,bytes([90])*n)
 call(frame,1)
 for name,data in (('barb',core),('barbPauseScene',scene),('bladeLevel',blade),('barbPauseState',pause+b'Z')):
  assert cpu.mem[sym[name]:sym[name]+len(data)]==data,(frame,name)
assert cpu.spi[:129024]==bytes([165])*129024
report=dict(passed=True,rom_sha256=hashlib.sha256((O/'BARBARIN.UZE').read_bytes()).hexdigest(),
    cases=512,snapshot_bytes=139,all_eight_slots=True,frame_wrap=True,pause_edges_restored=True,
    display_byte_not_restored=True,no_adjacent_writes=True,abi_preserved=True)
(R/'build/pause-snapshot-check.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps(report,indent=2))
