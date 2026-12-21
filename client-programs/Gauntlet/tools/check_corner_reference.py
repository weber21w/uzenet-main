"""Verify NES terrain clearance and cardinal-to-diagonal corner assistance."""
import json, sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'build/python'))
from py65.devices.mpu6502 import MPU

rom=list((ROOT/'build/characters/right-game.cpu').read_bytes())
ram=(ROOT/'build/tas/reference.ram').read_bytes()
prg=(ROOT/'assets/Gauntlet (USA).nes').read_bytes()[16:]
assert bytes(rom[0x8723:0x8b47])==prg[8192+0x723:8192+0xb47]

def execute(mem,pc):
 m=MPU(memory=mem);m.x=0;m.pc=pc;m.sp=0xfd
 mem[0x1fe:0x200]=[0xfe,0x7f]
 for _ in range(20000):
  if m.pc==0x7fff:return
  m.step()
 raise AssertionError(hex(m.pc))

cases=0
for direction,pc in enumerate((0x891b,0x895c,0x89a6,0x89e7)):
 for forward in range(16,33):
  for cross in range(-20,21):
   dx,dy=((cross,forward),(forward,cross),(cross,-forward),(-forward,cross))[direction]
   mem=rom.copy();mem[0x480]=mem[0x500]=64;mem[0x21]=mem[0x23]=0
   mem[0x70]=(128+dx)//2;mem[0x8c]=((128+dx)&1)*128
   mem[0x71]=(128+dy)//2;mem[0x8d]=((128+dy)&1)*128
   execute(mem,pc)
   clearance=mem[0x8c if direction&1 else 0x8d]
   expected=128 if abs(cross)>=16 else forward-16+max(abs(cross)-8,0)
   assert clearance==expected,(direction,forward,cross,clearance,expected)
   cases+=1
mem=rom.copy();mem[:2048]=ram[146*2048:147*2048];mem[0x81]=2
execute(mem,0x8723)
assert mem[0x82]==8,mem[0x82]
# Execute the original movement decision up to coordinate application. The
# doorway update takes the normal up/right two-pixel move, without a pause.
assert bytes(rom[0x868a:0x8cd9])==prg[8192+0x68a:8192+0xcd9]
mem=rom.copy();mem[:2048]=ram[152*2048:153*2048]
m=MPU(memory=mem);m.pc=0x868a;m.x=0
for _ in range(30000):
 if m.pc==0x8cd9:break
 m.step()
else:raise AssertionError(hex(m.pc))
assert (mem[0x81],mem[0x82],mem[0x600])==(3,2,0)
update153=dict(direction=mem[0x81],speed=mem[0x82],cooldown=mem[0x600])
def decision(mem):
 m=MPU(memory=mem);m.pc=0x868a;m.x=0
 for _ in range(30000):
  if m.pc==0x8cd9:return mem[0x81],mem[0x82]
  m.step()
 raise AssertionError(hex(m.pc))
mem=rom.copy();mem[:2048]=ram[192*2048:193*2048]
assert decision(mem)==(1,2)
guide_cases=0
for hero in range(4):
 for dx,dy,pad in ((1,0,1),(-1,0,2),(0,1,4),(0,-1,8)):
  for side in (-1,1):
   mem=rom.copy();mem[:2048]=[0]*2048;mem[0x100:0x120]=[128]*32
   mem[0xa6]=hero;mem[0xa7]=128;mem[0x9d]=pad
   px=160-10*dx+14*side*abs(dy);py=160-10*dy+14*side*abs(dx)
   mem[0x480]=px//2;mem[0x500]=py//2
   mem[0x300+10*4+10//8]=1<<(10%8)
   execute(mem,0x8e05)
   gx,gy=dx or side,dy or side
   expected=(1 if gx>0 else 7) if gy>0 else (3 if gx>0 else 5)
   assert decision(mem)==(expected,2 if hero==3 else 1),(hero,dx,dy,side)
   guide_cases+=1
fallback_cases=0
for hero in range(4):
 for dx,dy,pad in ((1,1,5),(1,-1,9),(-1,1,6),(-1,-1,10)):
  for blocked_axis in ('x','y'):
   mem=rom.copy();mem[:2048]=[0]*2048;mem[0x100:0x120]=[128]*32
   mem[0xa6]=hero;mem[0xa7]=128;mem[0x9d]=pad
   px=160-16*dx if blocked_axis=='x' else 160
   py=160-16*dy if blocked_axis=='y' else 160
   mem[0x480]=px//2;mem[0x500]=py//2
   mem[0x300+10*4+10//8]=1<<(10%8)
   execute(mem,0x8e05)
   direction=(0 if dy>0 else 4) if blocked_axis=='x' else (2 if dx>0 else 6)
   assert decision(mem)==(direction,(1,2,2,3)[hero]),(hero,dx,dy,blocked_axis,decision(mem))
   fallback_cases+=1
mem=rom.copy();mem[:2048]=ram[319*2048:320*2048]
assert decision(mem)==(0,3)
combined_cases=0
for hero in range(4):
 for dx,dy,pad in ((1,1,5),(1,-1,9),(-1,1,6),(-1,-1,10)):
  for axis in ('x','y'):
   mem=rom.copy();mem[:2048]=[0]*2048;mem[0x100:0x120]=[128]*32
   mem[0xa6]=hero;mem[0xa7]=128;mem[0x9d]=pad
   px=160-16*dx if axis=='x' else 160+9*dx
   py=160-16*dy if axis=='y' else 160+9*dy
   mem[0x480]=px//2;mem[0x500]=py//2;mem[0x23]=(px&1)*128;mem[0x21]=(py&1)*128
   mem[0x300+10*4+10//8]=1<<(10%8)
   execute(mem,0x8e05)
   direction=(1 if dx>0 else 7) if dy>0 else (3 if dx>0 else 5)
   assert decision(mem)==(direction,2 if hero==3 else 1),(hero,dx,dy,axis,decision(mem))
   combined_cases+=1
mem=rom.copy();mem[:2048]=ram[322*2048:323*2048]
assert decision(mem)==(7,2)
report=dict(passed=True,combined_diagonal_cases=combined_cases,update_323=dict(direction=7,speed=2),cardinal_cases=cases,diagonal_guide_cases=guide_cases,diagonal_cardinal_fallback_cases=fallback_cases,update_320=dict(direction=0,speed=3),update_147_clearance=8,
 update_153=update153,update_193=dict(direction=1,speed=2),
 scope='Original cardinal clearance, 32 corner-guide cases, 32 terrain fallback cases, 32 combined-diagonal cases and TAS decisions 153/193/320/323. Nonzero diagonal clearance, object fallback and actor parity remain unverified.')
(ROOT/'build/corner-reference.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))

mem=rom.copy();mem[:2048]=ram[520*2048:521*2048]
assert decision(mem)==(5,1)
partial_cases=0
for hero in range(4):
 for dx,dy,pad in ((1,1,5),(1,-1,9),(-1,1,6),(-1,-1,10)):
  for axis in ('x','y'):
   mem=rom.copy();mem[:2048]=[0]*2048;mem[0x100:0x120]=[128]*32
   mem[0xa6]=hero;mem[0xa7]=128;mem[0x9d]=pad
   px=160-dx*(17 if axis=='x' else 7)
   py=160-dy*(17 if axis=='y' else 7)
   mem[0x480]=px//2;mem[0x500]=py//2;mem[0x23]=(px&1)*128;mem[0x21]=(py&1)*128
   mem[0x300+10*4+10//8]=1<<(10%8)
   execute(mem,0x8e05)
   direction=(1 if dx>0 else 7) if dy>0 else (3 if dx>0 else 5)
   assert decision(mem)==(direction,1),(hero,dx,dy,axis,decision(mem))
   partial_cases+=1
report['scope']='Original cardinal, corner-guide, fallback, combined and partial diagonal terrain clearance; includes TAS521. Object fallback and full actor parity remain unverified.'
report['partial_diagonal_cases']=partial_cases
report['update_521']=dict(direction=5,speed=1)
(ROOT/'build/corner-reference.json').write_text(json.dumps(report,indent=2))
print('Partial diagonal reference passed:',partial_cases)

mem=rom.copy();mem[:2048]=ram[552*2048:553*2048]
assert decision(mem)==(2,3)
object_fallback_cases=0
for kind in (2,4,5,6,7,8,9,13,14):
 assert not rom[0xbbdc+kind]&16
 for hero in range(4):
  for dx,dy,pad in ((1,1,5),(1,-1,9),(-1,1,6),(-1,-1,10)):
   for axis in ('x','y'):
    mem=rom.copy();mem[:2048]=[0]*2048;mem[0x100:0x120]=[128]*32
    mem[0xa6]=hero;mem[0xa7]=128;mem[0x9d]=pad
    px=160-16*dx if axis=='x' else 160-7*dx
    py=160-16*dy if axis=='y' else 160-7*dy
    mem[0x480]=px//2;mem[0x500]=py//2;mem[0x23]=(px&1)*128;mem[0x21]=(py&1)*128
    mem[0x430]=kind;mem[0x4b0]=80;mem[0x530]=80;mem[0x10a]=48;mem[0x3b0]=128
    direction=(0 if dy>0 else 4) if axis=='x' else (2 if dx>0 else 6)
    assert decision(mem)==(direction,(1,2,2,3)[hero]),(kind,hero,dx,dy,axis,decision(mem))
    object_fallback_cases+=1
report['object_fallback_cases']=object_fallback_cases
report['update_553']=dict(direction=2,speed=3)
report['scope']='Original terrain and non-melee object clearance, including TAS553 and288 object fallback cases. Full actor parity remains unverified.'
(ROOT/'build/corner-reference.json').write_text(json.dumps(report,indent=2))
print('Object fallback reference passed:',object_fallback_cases)
