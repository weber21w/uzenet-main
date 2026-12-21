"""Execute the original switch-chain routine, including neighbour redraws."""
import json,sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'build/python'))
from py65.devices.mpu6502 import MPU
ROM=list((ROOT/'build/characters/right-game.cpu').read_bytes())
RAM=(ROOT/'build/tas/reference.ram').read_bytes()
cases=[]
for slot in (42,46,47,68,71):
 for tail in (0,14):
  for pending in (0,4,5,7):
   m=ROM.copy();m[:2048]=RAM[1835*2048:1836*2048]
   m[0x6a]=slot;m[0x6f]=tail;m[0x6e]=(tail+pending)&15
   head=m[0x6e];kind=m[0x400+slot];next_slot=m[0x580+slot]
   c=MPU(memory=m);c.pc=0xae61;c.sp=0xfd;m[0x1fe:0x200]=[254,127]
   for _ in range(100000):
    if c.pc==0x7fff:break
    c.step()
   else:raise AssertionError(hex(c.pc))
   allowed=((head-tail)&255)<5
   assert m[0x400+slot]==(0 if allowed else kind)
   assert m[0x6a]==(next_slot if allowed else slot)
   draws=(m[0x6e]-head)&15
   assert draws==({42:4,46:6,47:3,68:1,71:1}[slot] if allowed else 0),(slot,draws)
   cases.append(dict(slot=slot,kind=kind,tail=tail,pending=pending,removed=allowed,draws=draws))
(ROOT/'build/switch-wall1838-reference.json').write_text(json.dumps(dict(passed=True,cases=cases,scope='Original $ae61: one linked wall per update, complete neighbour redraws, unsigned queue threshold and ring-wrap controls.'),indent=2)+'\n')
print('Passed',len(cases),'original-ROM switch-wall cases')
