"""Compare wrapped zero-page exit selection with original 6502 instructions."""
from pathlib import Path
import json,sys
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'build/python'))
from py65.devices.mpu6502 import MPU
rom=list(next((ROOT/'build/move15873').glob('probe-15733-83bd-*.cpu')).read_bytes())
blob=(ROOT/'default/LVL048.DAT').read_bytes()
checks=0
for seed in range(256):
 for phase in range(256):
  m=rom.copy();m[5]=(phase-1)&255;m[8]=seed;m[0x108]=seed^255;m[0x75]=24
  cpu=MPU(memory=m);cpu.pc=0x83bd;cpu.x=96
  for _ in range(200):
   if cpu.pc==0x83d3:break
   cpu.step()
  else:raise AssertionError(hex(cpu.pc))
  assert blob[(((phase-1)&255)^seed)+1 & 255]==m[0x75]-1,(seed,phase)
  checks+=1
report=dict(passed=True,cases=checks,scope='All byte seeds and clock phases, actual X=96 zero-page wrap, poisoned unwrapped address; original ROM instructions versus SD directory.')
(ROOT/'build/move15873/selector.json').write_text(json.dumps(report,indent=2)+'\n')
print(report)
