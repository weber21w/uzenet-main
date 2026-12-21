"""Original NES demon projectile damage, absorption and owner-exclusion controls."""
import json,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'build/python'))
from py65.devices.mpu6502 import MPU
ROM=list((ROOT/'build/characters/right-game.cpu').read_bytes())
RAM=(ROOT/'build/tas/reference.ram').read_bytes()
CASES=[(63,408,184,20,2),(83,408,184,20,2),(63,418,184,20,2),(63,408,186,20,2)]+[(63,408,184,k,h) for k,h in ((18,1),(18,2),(19,1),(19,3),(20,3),(28,1),(29,2),(36,3))]
CASES += [(63,x,y,34,1) for x in (400,402,408,414,416) for y in (168,174,176,178,184)]
CASES += [(63,408,184,24,hp) for hp in (1,20)]
results=[]
for owner,x,y,kind,hp in CASES:
 mem=ROM.copy();mem[:2048]=RAM[1241*2048:1242*2048]
 mem[0x300:0x380]=[0]*128;mem[0x100:0x120]=[128]*32;mem[0x380:0x400]=[128]*128;mem[0x400:0x480]=[0]*128
 mem[0x119]=83;mem[0x453]=kind;mem[0x4d3]=200;mem[0x553]=84;mem[0x5d3]=hp;mem[0x400+owner]=20
 mem[0x39:0x43]=[128]*10;mem[0x40]=91;mem[0x36]=owner;mem[0x4a]=x//2;mem[0x54]=y//2
 mem[0x5f]=144;mem[0x61]=32;mem[0x0c]=0
 cpu=MPU(memory=mem);cpu.pc=0xb0d6;cpu.sp=0xfd;mem[0x1fe:0x200]=[254,127]
 for _ in range(100000):
  if cpu.pc==0x7fff:break
  cpu.step()
 else:raise AssertionError(hex(cpu.pc))
 stopped=mem[0x40]==128
 assert stopped==(owner==63 and 400<=x<=416 and 168<=y<=184 and ((x//2|y//2)&7)!=0),(owner,x,y,mem[0x40])
 expected_kind=kind
 expected_hp=hp
 if stopped and kind not in (20,24):
  if hp==1:expected_kind=0
  else:
   expected_hp=hp-1
   if kind>=28:expected_kind=kind-1
 assert (mem[0x453],mem[0x5d3])==(expected_kind,expected_hp),(kind,hp,mem[0x453],mem[0x5d3])
 results.append(dict(owner=owner,x=x,y=y,stopped=stopped,kind=kind,hp=hp,expected_kind=expected_kind,expected_hp=expected_hp))
report=dict(passed=True,cases=results,scope='Original ROM demon projectile collisions: ghost/grunt damage and kills, generator damage and degradation, same-family immunity and owner/edge controls.')
(ROOT/'build/demon2120-reference.json').write_text(json.dumps(report,indent=2)+'\n')
print('Passed',len(results),'ROM demon absorption cases')
