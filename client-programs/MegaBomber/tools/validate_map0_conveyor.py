#!/usr/bin/env python3
"""Validate CONVEYOR AREA geometry and its fixed R/D/L/U loop."""
from pathlib import Path
import re
UP,DOWN,LEFT,RIGHT=1,2,4,8
L,R,T,B=8,20,5,17

def d(x,y):
    if y==T and L<=x<=R: return DOWN if x==R else RIGHT
    if x==R and T<=y<=B: return LEFT if y==B else DOWN
    if y==B and L<=x<=R: return UP if x==L else LEFT
    if x==L and T<=y<=B: return RIGHT if y==T else UP
    return 0

x,y=L,T
seen=[]
for step in range(64):
    if (x,y)==(L,T) and step:
        assert step==48, f'loop length {step}, expected 48'
        break
    assert (x,y) not in seen, f'premature cycle at {(x,y)}'
    seen.append((x,y))
    direction=d(x,y)
    assert direction, f'no conveyor direction at {(x,y)}'
    if direction==UP: y-=1
    elif direction==DOWN: y+=1
    elif direction==LEFT: x-=1
    else: x+=1
else:
    raise AssertionError('loop did not close')

assert d(R,T)==DOWN and d(R,B)==LEFT and d(L,B)==UP and d(L,T)==RIGHT

# Parse the 15x11 immutable map and ensure every 16x16 conveyor cell is either
# floor/soft-block/player-space, never an indestructible W cell.
p=Path(__file__).resolve().parents[1]/'data/graphics/map0/map.inc'
s=p.read_text().split('const char GameMaps[] PROGMEM = {',1)[1].split('};',1)[0]
toks=[t.strip() for t in s.replace('\n','').split(',') if t.strip()]
assert len(toks)==165
for sy in range(11):
    for sx in range(15):
        x0=sx*2; y0=1+sy*2
        on=((y0 in (T,B) and L<=x0<=R) or
            (x0 in (L,R) and T<=y0<=B))
        if on:
            assert toks[sy*15+sx] != 'W', f'hard wall under conveyor at {(x0,y0)}'
print('PASS: Map0 conveyor is a closed 48-tile R/D/L/U loop with no hard walls underneath')
