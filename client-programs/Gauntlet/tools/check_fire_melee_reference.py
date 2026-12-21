"""Original-ROM shooting interruption of melee and occupied-shot controls."""
import json,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'build/python'))
from py65.devices.mpu6502 import MPU
ROM=list((ROOT/'build/characters/right-game.cpu').read_bytes())
RAM=(ROOT/'build/tas/reference.ram').read_bytes()
def run(tick,hero=None,occupied=None):
 mem=ROM.copy();mem[:2048]=RAM[tick*2048:(tick+1)*2048]
 if hero is not None:mem[0xa6]=hero
 if occupied is not None:
  mem[0x9d]|=128;mem[0x41]=27 if occupied else 128
 cpu=MPU(memory=mem);cpu.pc=0xc49a;cpu.x=0;cpu.sp=0xfd;calls=[]
 for _ in range(30000):
  if cpu.pc==0x815f:calls.append(cpu.y)
  cpu.step()
  if cpu.pc==0xc4b6:
   return dict(flags=mem[15],shot=mem[0x41],cooldown=mem[0x600],kind=mem[0x430],melee=calls,
               x=mem[0x480]*2+mem[0x23]/128,y=mem[0x500]*2+mem[0x21]/128)
 raise AssertionError(hex(cpu.pc))
cases=[]
for hero in range(4):
 for tick in (1014,1015):
  for occupied in (False,True):
   result=run(tick,hero,occupied)
   assert result['flags']==(128 if occupied else 64),result
   assert result['cooldown']==(1 if tick==1014 else 0),result
   cases.append(dict(hero=hero,update=tick+1,occupied=occupied,**result))
sequence=[dict(update=t+1,**run(t)) for t in range(1013,1021)]
assert [(c['update'],c['melee']) for c in sequence if c['melee']]==[(1014,[48]),(1019,[48])]
assert sequence[-1]['x']==476 and sequence[-1]['y']==270 and sequence[-1]['kind']==0
report=dict(passed=True,cases=cases,sequence=sequence,scope='Original complete player update: shot launch replaces melee flag even during initial recovery; an occupied projectile slot preserves it. Actual TAS sequence destroys generator on1019 and moves on1021.')
(ROOT/'build/fire1021-reference.json').write_text(json.dumps(report,indent=2)+'\n')
print('Passed',len(cases),'ROM fire/melee cases and TAS contact sequence')
