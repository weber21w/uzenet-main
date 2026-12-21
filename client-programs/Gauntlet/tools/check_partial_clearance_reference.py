"""Original-ROM partial actor clearance before a melee contact update."""
import json,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];sys.path.insert(0,str(ROOT/'build/python'))
from py65.devices.mpu6502 import MPU
rom=list((ROOT/'build/characters/right-game.cpu').read_bytes());ram=(ROOT/'build/tas/reference.ram').read_bytes()
prg=(ROOT/'assets/Gauntlet (USA).nes').read_bytes()[16:]
assert bytes(rom[0x8000:0xa000])==prg[8192:16384]
def update(mem):
 m=MPU(memory=mem);m.pc=0xc49a;m.x=0;m.sp=0xfd;contacts=[]
 for _ in range(30000):
  if m.pc==0xc4b6:return dict(x=mem[0x480]*2+(mem[0x23]>>7),y=mem[0x500]*2+(mem[0x21]>>7),contacts=contacts,kind=mem[0x43d])
  if m.pc==0x815f:contacts.append(m.y)
  m.step()
 raise AssertionError(hex(m.pc))
actual=[]
for tick in (408,409):
 mem=rom.copy();mem[:2048]=ram[tick*2048:(tick+1)*2048];actual.append(update(mem))
assert actual[0]==dict(x=49,y=336,contacts=[],kind=31)
assert actual[1]['contacts']==[61] and actual[1]['y']==336 and actual[1]['kind']==0
cases=[]
for hero,speed in enumerate((1,2,2,3)):
 for dx,dy,pad in ((1,0,1),(-1,0,2),(0,1,4),(0,-1,8)):
  for gap in (1,2):
   mem=rom.copy();mem[:2048]=[0]*2048;mem[0x100:0x120]=[128]*32
   mem[0xa6]=hero;mem[0xa7]=128;mem[0x9d]=pad;mem[0xb2]=100;mem[9]=59
   mem[0x43d]=31;mem[0x4bd]=64;mem[0x53d]=40;mem[0x5bd]=1
   mem[0x108]=61;mem[0x3bd]=128
   px,py=128-dx*(16+gap),80-dy*(16+gap)
   mem[0x480]=px//2;mem[0x500]=py//2;mem[0x23]=(px&1)*128;mem[0x21]=(py&1)*128
   # Broad camera bounds, in half-pixel coordinates.
   mem[0x60]=0;mem[0x5f]=0;mem[0x62]=0;mem[0x61]=0
   result=update(mem);distance=min(speed,gap)
   assert (result['x'],result['y'],result['contacts'],result['kind'])==(px+dx*distance,py+dy*distance,[],31),(hero,dx,dy,gap,result)
   cases.append(dict(hero=hero,dx=dx,dy=dy,gap=gap,distance=distance))
report=dict(passed=True,tas_updates_409_410=actual,partial_clearance_cases=cases,scope='Original full player update; real TAS snapshots and 32 base-class cardinal approaches to a live generator, with no combat/drawing stubs.')
(ROOT/'build/clearance409-reference.json').write_text(json.dumps(report,indent=2)+'\n');print('Partial-clearance reference passed:',len(cases),'cases')
