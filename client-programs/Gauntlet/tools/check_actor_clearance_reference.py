"""Compare clipped actor-entry collision with original NES cardinal clearance.

Covers existing overlaps, odd pixels, all four axes and base speeds1..3.
Diagonal clearance and complete multiplayer actor parity are not certified.
"""
import sys,json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'build/python'))
from py65.devices.mpu6502 import MPU
r=list((ROOT/'build/characters/right-game.cpu').read_bytes())
prg=(ROOT/'assets/Gauntlet (USA).nes').read_bytes()[16:]
assert bytes(r[0x8723:0x8b47])==prg[8192+0x723:8192+0xb47]
n=0
for direction,pc in enumerate((0x891b,0x895c,0x89a6,0x89e7)):
 for f in range(-20,24):
  for c in range(-20,21):
   for speed in (1,2,3):
    dx,dy=((c,f),(f,c),(c,-f),(-f,c))[direction];sx,sy=((0,1),(1,0),(0,-1),(-1,0))[direction]
    mem=r.copy();mem[0x480]=mem[0x500]=64;mem[0x21]=mem[0x23]=0
    mem[0x70]=(128+dx)//2;mem[0x8c]=((128+dx)&1)*128;mem[0x71]=(128+dy)//2;mem[0x8d]=((128+dy)&1)*128
    mem[0x1fe:0x200]=[254,127];m=MPU(memory=mem);m.pc=pc;m.sp=253;m.x=0
    for _ in range(400):
     if m.pc==0x7fff:break
     m.step()
    else:raise AssertionError(hex(m.pc))
    clearance=mem[0x8c if direction&1 else 0x8d]
    def inside(x,y):return abs(x)<16 and abs(y)<16 and abs(x)+abs(y)<24
    predicted=inside(dx-sx*speed,dy-sy*speed) and not inside(dx,dy)
    assert predicted==(clearance<speed),(direction,f,c,speed,clearance,predicted)
    n+=1
ram=(ROOT/'build/tas/reference.ram').read_bytes()
mem=r.copy();mem[:2048]=ram[685*2048:686*2048]
m=MPU(memory=mem);m.pc=0xc49a;m.x=0;m.sp=0xfd;attacks=0
for _ in range(30000):
 if m.pc==0xc4b6:break
 if m.pc==0x815f:attacks+=1
 m.step()
else:raise AssertionError(hex(m.pc))
position=(mem[0x480]*2+(mem[0x23]>>7),mem[0x500]*2+(mem[0x21]>>7))
assert position==(337,200) and attacks==0 and mem[0x420]==19
report=dict(passed=True,cardinal_cases=n,update686=dict(position=position,attacks=attacks,grunt_kind=mem[0x420]),scope=__doc__)
(ROOT/'build/actor-clearance686-reference.json').write_text(json.dumps(report,indent=2)+'\n')
print('Original ROM actor clearance passed:',n)
