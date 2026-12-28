#!/usr/bin/env python3
"""Execute every odd-X fragment/flip on compact fallback and bound its cost."""
from pathlib import Path
import itertools,sys
root=Path(__file__).resolve().parents[2];sys.path.insert(0,str(root/'tools'))
from blitter_runner import BlitterRunner,load_validation
v=load_validation(root);r=BlitterRunner(root/'arcade/generated/game_blitter_turbo.s','fast',v)
maximum=cases=0
sources=[bytes([v])*32 for v in (0x11,0xf1,0x1f,0xff)]+[bytes(((i*11)^((i//4)*5))&255 for i in range(32))]
for pattern,dx,dy,fx,fy,bank in itertools.product(range(len(sources)),(1,3,5,7),range(8),(False,True),(False,True),(0,1)):
 source=sources[pattern];total=0
 for ty in range(2 if dy else 1):
  for tx in range(2):
   kw=dict(dx=dx,dy=dy,xtile=tx,ytile=ty,flip_x=fx,flip_y=fy)
   cycles,actual=r.run(source,bytes([v.STD_TO_EXT[0x34]])*32,bank=bank,**kw)
   assert actual==v.reference(source,bytearray([v.STD_TO_EXT[0x34]])*32,**kw),(pattern,dx,dy,fx,fy,bank,tx,ty)
   total+=cycles;cases+=1
 maximum=max(maximum,total)
# Include four fresh background copies, a full56-cell restore, plus500
# compositor/tail cycles;400 ISR cycles/line are already reserved.
bound=maximum+4*182+56*11+500;budget=6*(1820-400)
assert bound<budget,(maximum,bound,budget)
print(f'Compact odd-X PASS: {cases} assembly/reference cases; max source{maximum}, conservative total{bound} <6-line CPU budget{budget}')
