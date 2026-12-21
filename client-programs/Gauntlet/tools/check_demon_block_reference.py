"""Original NES demon projectile absorption and owner-exclusion controls."""
import json,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'build/python'))
from py65.devices.mpu6502 import MPU
ROM=list((ROOT/'build/characters/right-game.cpu').read_bytes())
RAM=(ROOT/'build/tas/reference.ram').read_bytes()
CASES=[(63,408,184),(83,408,184),(63,418,184),(63,408,186)]
results=[]
for owner,x,y in CASES:
 mem=ROM.copy();mem[:2048]=RAM[1241*2048:1242*2048]
 mem[0x300:0x380]=[0]*128;mem[0x100:0x120]=[128]*32;mem[0x380:0x400]=[128]*128;mem[0x400:0x480]=[0]*128
 mem[0x119]=83;mem[0x453]=20;mem[0x4d3]=200;mem[0x553]=84;mem[0x5d3]=2;mem[0x400+owner]=20
 mem[0x39:0x43]=[128]*10;mem[0x40]=91;mem[0x36]=owner;mem[0x4a]=x//2;mem[0x54]=y//2
 mem[0x5f]=144;mem[0x61]=32;mem[0x0c]=0
 cpu=MPU(memory=mem);cpu.pc=0xb0d6;cpu.sp=0xfd;mem[0x1fe:0x200]=[254,127]
 for _ in range(100000):
  if cpu.pc==0x7fff:break
  cpu.step()
 else:raise AssertionError(hex(cpu.pc))
 stopped=mem[0x40]==128
 assert stopped==(owner==63 and x==408 and y==184),(owner,x,y,mem[0x40])
 assert mem[0x453]==20 and mem[0x5d3]==2
 results.append(dict(owner=owner,x=x,y=y,stopped=stopped))
report=dict(passed=True,cases=results,scope='Actual NES $b0d6 collision pass: same-family projectile absorption, owner exclusion and inclusive far-edge controls; target takes no damage.')
(ROOT/'build/demon1248-reference.json').write_text(json.dumps(report,indent=2)+'\n')
print('Passed',len(results),'ROM demon absorption cases')
