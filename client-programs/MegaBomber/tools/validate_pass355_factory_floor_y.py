#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
g=(R/'gamedefines.h').read_text()
assert '#define CONV_L 8' in g and '#define CONV_R 20' in g
assert '#define CONV_T 4' in g and '#define CONV_B 16' in g  # pass364: up one metatile
assert '#define CONV_T 5' not in g and '#define CONV_B 17' not in g
logic=(R/'logic.h').read_text()
for tok in ('SetMapTile(x,CONV_T,SPECIAL_START+8)',
            'SetMapTile(x,CONV_B,SPECIAL_START+8)',
            'for(u8 y=CONV_T+2;y<=CONV_B-2;y+=2)',
            'Map0ConveyorSubTile'):
    assert tok in logic
val=(R/'tools/validate_map1_conveyor.py').read_text()
assert 'L,R,T,B=8,20,4,16' in val
assert 'x0=sx*2; y0=sy*2' in val
print('PASS: FACTORY FLOOR conveyor at Y=4..16 (pass364) and aligned to arena-origin-zero metatile rows')
