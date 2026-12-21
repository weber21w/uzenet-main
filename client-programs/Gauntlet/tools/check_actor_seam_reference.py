"""Execute the original ghost movement routine across each horizontal seam."""
import json,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'build/python'))
from py65.devices.mpu6502 import MPU
ROM=list((ROOT/'build/characters/right-game.cpu').read_bytes())
RAM=(ROOT/'build/tas/reference.ram').read_bytes()
cases=[]
for start,target in ((0,476),(63,32)):
 mem=ROM.copy();mem[:2048]=RAM[1021*2048:1022*2048]
 mem[0x300:0x380]=[0]*128;mem[0x100:0x120]=[128]*32;mem[0x380:0x400]=[128]*128
 mem[0x400:0x480]=[0]*128;mem[0x461]=18;mem[0x4e1]=start*4;mem[0x561]=112;mem[0x5e1]=3
 mem[0x100+start//2]=97;mem[0x480]=target//2;mem[0x500]=135;mem[0x75]=mem[0x73]=97
 cpu=MPU(memory=mem);cpu.pc=0x8fc0;cpu.y=97;cpu.sp=0xfd;mem[0x1fe:0x200]=[254,127]
 for _ in range(100000):
  if cpu.pc==0x7fff:break
  cpu.step()
 else:raise AssertionError(hex(cpu.pc))
 x,y=mem[0x4e1]*2,mem[0x561]*2
 assert (x,y)==(504 if start==0 else 0,232),(start,x,y)
 cases.append(dict(start_x=start*8,target_x=target,x=x,y=y))
report=dict(passed=True,cases=cases,scope='Actual ROM $8fc0 ghost movement in empty-world fixtures, crossing left/right seam; no movement stubs or injected outcomes.')
(ROOT/'build/seam1037-reference.json').write_text(json.dumps(report,indent=2)+'\n')
print('Passed original-ROM ghost seam crossings')
