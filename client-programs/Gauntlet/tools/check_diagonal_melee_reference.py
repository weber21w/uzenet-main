"""Execute original player movement/melee at a blocked diagonal approach."""
import json,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'build/python'))
from py65.devices.mpu6502 import MPU
ROM=list((ROOT/'build/characters/right-game.cpu').read_bytes())
RAM=(ROOT/'build/tas/reference.ram').read_bytes()
def run(tick,hero=None,buttons=None):
 mem=ROM.copy();mem[:2048]=RAM[tick*2048:(tick+1)*2048]
 if hero is not None:mem[0xa6]=hero
 if buttons is not None:mem[0x9d]=buttons
 cpu=MPU(memory=mem);cpu.pc=0xc49a;cpu.x=0;cpu.sp=0xfd;calls=[]
 for _ in range(30000):
  if cpu.pc==0x815f:calls.append(cpu.y)
  cpu.step()
  if cpu.pc==0xc4b6:
   return dict(x=mem[0x480]*2+mem[0x23]/128,y=mem[0x500]*2+mem[0x21]/128,
               kind=mem[0x430],hp=mem[0x5b0],melee=calls)
 raise AssertionError(hex(cpu.pc))
cases=[]
for hero in range(4):
 contact=run(1013,hero,9);right=run(1013,hero,1)
 assert contact==dict(x=474,y=272,kind=28,hp=1,melee=[48]),contact
 assert right['x']>474 and right['y']==272 and right['melee']==[],right
 cases.append(dict(hero=hero,diagonal=contact,horizontal_control=right))
sequence=[run(i) for i in (1012,1013,1014)]
assert all(c['x']==474 and c['y']==272 for c in sequence)
assert [c['melee'] for c in sequence]==[[],[48],[]]
report=dict(passed=True,cases=cases,approach_contact_recovery=sequence,
 scope='Original full player update for four base heroes: blocked diagonal enters melee without taking the available horizontal step; horizontal-only control moves. No expected outcomes injected into execution.')
(ROOT/'build/diagonal1014-reference.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
