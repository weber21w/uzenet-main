"""Linked eight-bit input mapping and fixed-cadence foreground bell scheduler."""
from pathlib import Path
import json,random,hashlib
import sfa_avr_model as avr
R=Path(__file__).resolve().parents[1];O=R/'default'
avr.artifact=lambda profile,suffix:O/('Barbarian'+suffix)
class CPU(avr.AVR):
 def before_step(self):
  if self.pc==self.sym['AudioPlay']:
   self.plays.append((self.r[24],self.r[22],self.r[20]));return True
  if self.pc==self.sym['ReadJoypad']:
   self.setword(24,self.pads[self.r[24]]);self.pc=self.calls.pop();return False
  return False
c=CPU('three');c.sym=avr.symbols('three');s=c.sym
c.flash[:61440]=(O/'BARBARIN.UZE').read_bytes()[512:61952];c.r[1]=0;c.plays=[]
def mapped(p):return ((p>>4)&15)|(16 if p&3 else 0)|(32 if p&8 else 0)|(64 if p&4 else 0)
for p in range(65536):
 c.setword(24,p);c.calls=[];c.stack=[];c.run(s['BarbarianPadFromJoy'],-1)
 assert c.r[24]==mapped(p&255),(p,c.r[24])
rng=random.Random(0x434f4e54)
for i in range(1024):
 c.pads=[rng.randrange(65536),rng.randrange(65536)];dest=0xf000
 c.setword(24,dest);c.calls=[];c.stack=[];c.run(s['BarbarianReadInput'],-1)
 assert c.mem[dest:dest+4]==b''.join(mapped(p&255).to_bytes(2,'little') for p in c.pads)
priority=[4,3,3,3,5,5,1,5,4,3,1,1,4,4,4,4,2,1,1,1,1,2,1,1]
assert list(c.flash[s['samplePriorities']:s['samplePriorities']+24])==priority
cases=0
for rings in range(1,9):
 for remaining in range(96):
  for elapsed in range(7):
   c.mem[s['barbDeathBellFields']]=remaining;c.mem[s['barbDeathBellRings']]=rings
   c.r[24]=elapsed;c.plays=[];c.calls=[];c.stack=[];c.run(s['AudioAdvance'],-1)
   play=bool(remaining and elapsed>=remaining);left=rings-int(play)
   period=77 if left==7 else 83 if left==6 else 86
   want=0 if play and not left else (remaining+(period if play else 0)-elapsed)&255 if remaining else 0
   assert c.mem[s['barbDeathBellFields']]==want,(rings,remaining,elapsed)
   assert c.mem[s['barbDeathBellRings']]==left
   assert c.plays==([(4,0,0)] if play else [])
   cases+=1
rng=random.Random(0x42454c4c)
paused_cases=0
for owner in (0,128):
 for mode in range(1,5):
  for rings in range(1,9):
   for remaining in range(96):
    for elapsed in range(7):
     c.mem[s['barbPauseState']]=owner|mode
     c.mem[s['barbDeathBellFields']]=remaining;c.mem[s['barbDeathBellRings']]=rings
     c.r[24]=elapsed;c.plays=[];c.calls=[];c.stack=[];c.run(s['AudioAdvance'],-1)
     assert c.mem[s['barbDeathBellFields']]==remaining and c.mem[s['barbDeathBellRings']]==rings
     assert not c.plays
     paused_cases+=1
c.mem[s['barbPauseState']]=0
for first in (86,95):
 c.mem[s['barbDeathBellFields']]=first;c.mem[s['barbDeathBellRings']]=8;total=0;triggers=[]
 deadlines=[first]
 for interval in (77,83,86,86,86,86,86):deadlines.append(deadlines[-1]+interval)
 for i in range(500):
  elapsed=rng.randrange(1,7);previous=total;total+=elapsed
  c.r[24]=elapsed;c.plays=[];c.calls=[];c.stack=[];c.run(s['AudioAdvance'],-1)
  assert bool(c.plays)==any(previous<d<=total for d in deadlines)
  if c.plays:triggers.append(total)
 assert len(triggers)==8 and c.mem[s['barbDeathBellFields']]==0 and c.mem[s['barbDeathBellRings']]==0
report=dict(passed=True,input_masks=65536,input_pair_cases=1024,bell_countdown_cases=cases,
 paused_bell_cases=paused_cases,
 elapsed_field_batches=1000,bell_rings=8,initial_fields=[86,95],interval_fields=[77,83,86,86,86,86,86],
 no_loop_restart=True,rollover_safe_under_six_field_catchup=True,
 rom_sha256=hashlib.sha256((O/'BARBARIN.UZE').read_bytes()).hexdigest())
(R/'build/release-audit-20261029/audio-controls.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
