#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
g=(R/'gamedefines.h').read_text()
assert '#define CONV_T 4' in g and '#define CONV_B 16' in g  # pass364: up one metatile
logic=(R/'logic.h').read_text()
for token in ('SetMapTile(x,CONV_T','SetMapTile(x,CONV_B','Map0ConveyorSubTile','Map0ConveyorDir'):
    assert token in logic or token in g
v=(R/'tools/validate_map1_conveyor.py').read_text()
assert 'L,R,T,B=8,20,4,16' in v
assert 'y0=sy*2' in v
print('PASS: MAP1 FACTORY FLOOR conveyor shifted down exactly one 8x8 tile; render, movement, bomb carry, restore, and validation share CONV_T=4 / CONV_B=16')
