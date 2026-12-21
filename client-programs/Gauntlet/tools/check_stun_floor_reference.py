"""Original-ROM stun-floor edge clearance and center activation (TAS464)."""
import json,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'build/python'))
from py65.devices.mpu6502 import MPU
rom=list((ROOT/'build/characters/right-game.cpu').read_bytes())
ram=(ROOT/'build/tas/reference.ram').read_bytes()
prg=(ROOT/'assets/Gauntlet (USA).nes').read_bytes()[16:]
assert bytes(rom[0x8000:0xa000])==prg[8192:16384]
def update(mem):
 m=MPU(memory=mem);m.pc=0xc49a;m.x=0;m.sp=0xfd
 for _ in range(30000):
  if m.pc==0xc4b6:
   return dict(x=mem[0x480]*2+(mem[0x23]>>7),y=mem[0x500]*2+(mem[0x21]>>7),kind=mem[0x430],timer=mem[0x600])
  m.step()
 raise AssertionError(hex(m.pc))
mem=rom.copy();mem[:2048]=ram[463*2048:464*2048]
actual=update(mem)
assert actual==dict(x=82,y=203,kind=1,timer=1),actual
cases=[]
for hero in range(4):
 for dx in (-1,1):
  for dy in (-1,1):
   mem=rom.copy();mem[:2048]=[0]*2048;mem[0x100:0x120]=[128]*32
   mem[0xa6]=hero;mem[0xa7]=128;mem[0xb2]=100;mem[9]=59
   mem[0x430]=1;mem[0x4b0]=48;mem[0x530]=40;mem[0x106]=48;mem[0x3b0]=128
   px,py=96-dx*16,80+dy*3
   mem[0x480]=px//2;mem[0x23]=(px&1)*128;mem[0x500]=py//2;mem[0x21]=(py&1)*128
   mem[0x9d]=(1 if dx>0 else 2)|(4 if dy>0 else 8)
   result=update(mem);speed=2 if hero==3 else 1
   assert result==dict(x=px+dx*speed,y=py+dy*speed,kind=1,timer=1),(hero,dx,dy,result)
   cases.append(result)
 mem=rom.copy();mem[:2048]=ram[463*2048:464*2048];mem[0xa6]=hero;mem[0x480]=48;mem[0x500]=104;mem[0x23]=mem[0x21]=mem[0x9d]=0
 result=update(mem);assert result['kind']==0 and result['timer']==120,result
report=dict(passed=True,tas_update464=actual,edge_cases=len(cases),center_cases=4,scope='Full original player routine; passable leading edge and starting-center stun activation. Exact pickup boundary parity is not asserted.')
(ROOT/'build/stun464-reference.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
