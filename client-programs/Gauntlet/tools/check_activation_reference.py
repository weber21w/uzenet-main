"""Compare actor activation bounds with original NES camera/dispatch code."""
import json,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'build/python'))
from py65.devices.mpu6502 import MPU
rom=list((ROOT/'build/characters/right-game.cpu').read_bytes())
prg=(ROOT/'assets/Gauntlet (USA).nes').read_bytes()[16:]
for start,end in ((0x8e05,0x8ed6),(0x98fd,0x9999)):
 assert bytes(rom[start:end])==prg[8192+start-0x8000:8192+end-0x8000]

def run(mem,pc):
 m=MPU(memory=mem);m.pc=pc;m.sp=0xfd;mem[0x1fe:0x200]=[0xfe,0x7f]
 for _ in range(3000):
  if m.pc==0x7fff:return
  m.step()
 raise AssertionError(hex(m.pc))

cases=0
for wrap in (0,32):
 for px,py in ((0,0),(96,80),(121,121),(144,224),(221,66),(384,360),(510,478)):
  base=rom.copy();base[:2048]=[0]*2048
  base[0xa6]=3;base[0xa7]=128;base[0xc4]=wrap
  base[0x480]=px//2;base[0x500]=py//2
  base[0x23]=(px&1)*128;base[0x21]=(py&1)*128
  run(base,0x8e05)
  for tx in range(0,64,2):
   for ty in (0,1,2,8,9,10,16,27,28,29,40,58):
    mem=base.copy();mem[0x100:0x120]=[128]*32
    mem[0x100+tx//2]=2;mem[0x382]=128
    mem[0x402]=0x12;mem[0x482]=tx*4;mem[0x502]=ty*4
    # Record dispatch only. Real column scan, vertical gates and cooldown run.
    mem[0x8fc0:0x8fc5]=[0xa9,1,0x85,0xfe,0x60]
    run(mem,0x98fd)
    x=px//2-61;y=max(0,min(113,py//2-61))
    if not wrap:x=max(0,min(136,x))
    wanted=((tx//2-(((x+12)&255)//8))&31)<15 and ((ty*4-y-2)&255)<110
    assert bool(mem[0xfe])==wanted,(wrap,px,py,tx,ty,mem[0xfe],wanted)
    cases+=1
report=dict(passed=True,cases=cases,scope='NES camera clamp/wrap and column/row activation; render queue ordering is not asserted')
(ROOT/'build/activation-reference.json').write_text(json.dumps(report,indent=2))
print('Original NES activation cases passed:',cases)
