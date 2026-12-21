"""Original ROM generator placement beside half-tile actors."""
import json,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'build/python'))
from py65.devices.mpu6502 import MPU
ROM=list((ROOT/'build/characters/right-game.cpu').read_bytes())
RAM=(ROOT/'build/tas/reference.ram').read_bytes()
CASES=[(33,2,False),(34,0,False),(34,1,False),(34,2,False),(34,3,False),(34,4,False),(33,2,True)]
results=[]
for x,y,wall in CASES:
 mem=ROM.copy();mem[:2048]=RAM[1163*2048:1164*2048]
 mem[0x300:0x380]=[0]*128;mem[0x100:0x120]=[128]*32;mem[0x380:0x400]=[128]*128;mem[0x400:0x480]=[0]*128
 mem[0x40a]=35;mem[0x48a]=128;mem[0x50a]=16;mem[0x58a]=2
 mem[0x419]=20;mem[0x499]=x*4;mem[0x519]=y*4;mem[0x599]=2
 mem[0x110]=10;col=0x100+x//2;mem[0x399]=mem[col];mem[col]=25
 mem[0x65]=60;mem[0x3bc]=61;mem[0x3bd]=128;mem[5]=8;mem[0x75]=10;mem[0x6e]=mem[0x6f]=0
 if wall:mem[0x306]=2
 cpu=MPU(memory=mem);cpu.pc=0x9aab;cpu.y=10;cpu.sp=0xfd;mem[0x1fe:0x200]=[254,127]
 for _ in range(100000):
  if cpu.pc==0x7fff:break
  cpu.step()
 else:raise AssertionError(hex(cpu.pc))
 spawned=mem[0x43c]==20
 expected=not wall and (x==33 or y in (0,4))
 assert spawned==expected,(x,y,wall,spawned)
 if spawned:assert (mem[0x4bc],mem[0x53c],mem[0x5bc])==(136,8,2)
 results.append(dict(x=x,y=y,wall=wall,spawned=spawned))
report=dict(passed=True,cases=results,scope='Actual ROM $9aab generator with frame mask selecting only northeast; half-tile adjacent actor, vertical probe boundaries, and terrain obstruction.')
(ROOT/'build/generator1164-reference.json').write_text(json.dumps(report,indent=2)+'\n')
print('Passed',len(results),'ROM generator placement cases')
