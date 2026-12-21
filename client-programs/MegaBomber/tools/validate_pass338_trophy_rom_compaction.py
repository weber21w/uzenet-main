#!/usr/bin/env python3
from pathlib import Path
import re
R=Path(__file__).resolve().parents[1]
g=(R/'gui.h').read_text(); mk=(R/'default'/'Makefile').read_text()

# The pass337 quadratic path was visually good but pulled expensive 32-bit
# multiply/divide helpers into every map. Keep the behavior with a tiny fixed-
# point integrator instead.
assert 'ResultTrophyFlightY' not in g
assert 'ResultTrophySpinMap[8][16]' not in g
assert 'static const s8 ResultTrophyBounceV[12] PROGMEM' in g
assert 's16 y=' in g and 's8 vy=56;' in g
assert 'u8 gravity=(u8)(2U<<slot);' in g
assert 'while(x>target_x)' in g and 'x=(u8)(x-2U);' in g
assert '((x-target_x)>>3)&3U' in g

m=re.search(r'ResultTrophyBounceV\[12\] PROGMEM=\{([^}]*)\}',g,re.S)
assert m
vals=[int(x) for x in re.findall(r'-?\d+',m.group(1))]
assert vals==[-67,-93,-120,-62,-85,-104,-58,-79,-92,-53,-71,-78], vals

# Mirror the actual fixed-point motion. Each path must hit the floor once,
# rebound above its destination, finish within four pixels of the static slot,
# remain within the visible raster, and return the distance-derived four-phase spin to phase 0.
for row,ty in enumerate((4,8,12,16)):
    target_y=ty*8
    for slot,tx in enumerate((11,15,19)):
        target_x=tx*8
        x=224; y=(ty-4)*8; vy=56; bounced=False
        bounce=vals[row*3+slot]; gravity=2<<slot
        ys=[]; xs=[]; phases=[]; hit=False
        while x>target_x:
            x-=2
            y+=vy
            if not bounced:
                vy+=1
                if y>=150*8:
                    y=150*8; vy=bounce; bounced=True; hit=True
            else:
                vy+=gravity
            spin=((x-target_x)>>3)&3
            xs.append(x); ys.append(y/8.0); phases.append(spin)
        assert hit
        assert xs[-1]==target_x
        assert all(b<a for a,b in zip([224]+xs[:-1],xs))
        assert max(ys)<=150.0
        assert min(ys) >= 0.0
        assert min(ys) <= target_y-18.0, (row,slot,min(ys),target_y)
        assert abs(ys[-1]-target_y) <= 4.0, (row,slot,ys[-1],target_y)
        assert phases[-1]==0, (row,slot,phases[-1])

assert 'python3 ../tools/validate_pass338_trophy_rom_compaction.py' in mk
print('PASS: compact fixed-point trophy flight preserves continuous X, spin, floor contact, rebound, and exact score-slot landing')
