#!/usr/bin/env python3
from pathlib import Path
import re
ROOT=Path(__file__).resolve().parents[1]
off=(ROOT/'data/graphics/map16/tileoffsets.inc').read_text()
mp=(ROOT/'data/graphics/map16/map.inc').read_text()
logic=(ROOT/'logic.h').read_text()
rebuild=(ROOT/'tools/rebuild_extra_maps.py').read_text()
defs=(ROOT/'data/graphics/map16/defines.inc').read_text()
assert '#define NUMSPECIALTILES 64' in defs
assert '#define W WALL_START // hard wall' in mp

assert '#define BLOCK_END BLOCK_START+19' in off
assert '#define NUM_SPECIAL_TILES 64' in off
assert '#define MAGNET_LEFT_0     (SPECIAL_START+48)' in off
assert '#define MAGNET_LEFT_1     (SPECIAL_START+52)' in off
assert '#define MAGNET_RIGHT_0    (SPECIAL_START+56)' in off
assert '#define MAGNET_RIGHT_1    (SPECIAL_START+60)' in off
# 135 common + 20 powerup + 64 special + black = 220 flash tiles.
# Mode3 adds 36 to flash-tile IDs, so BLACK_TILE 219 maps to exactly 255.
assert '#define BLACK_TILE (SPECIAL_END+1)' in off
assert 'for i in (2,3,5,6)' in rebuild
assert 'range(47,51)' in rebuild

body=mp.split('const char GameMaps[] PROGMEM = {',1)[1].split('};',1)[0]
rows=[]
for line in body.splitlines():
    if '*/' not in line: continue
    line=line.split('*/',1)[1]
    toks=[x.strip() for x in line.split(',') if x.strip()]
    rows.append(toks)
assert len(rows)==11 and all(len(r)==15 for r in rows)
# Side magnets remain columns 0/14, permanent hardwalls start/end at 3/11.
for y in (1,3,5,7,9):
    for x in (3,5,7,9,11):
        if (x,y) in ((7,1),(7,5),(7,9)):
            continue
        assert rows[y][x]=='W', (x,y,rows[y][x])
    assert rows[y][1] != 'W' and rows[y][13] != 'W'
# Four starts have a 2x2 immediate escape pocket.
for x0,y0,sx,sy in ((1,0,1,1),(13,0,-1,1),(1,10,1,-1),(13,10,-1,-1)):
    assert rows[y0][x0]=='P'
    assert rows[y0][x0+sx]=='F'
    assert rows[y0+sy][x0]=='F'
    assert rows[y0+sy][x0+sx]=='F'
# Gate anchors are single metatiles and inset one logical cell from each edge.
assert '#define MAP15_GATE_TOP_Y (ARENA_START_Y+2)' in logic
assert '#define MAP15_GATE_BOTTOM_Y (ARENA_END_Y-2)' in logic
assert '#define MAP15_GATE_LEFT_X (ARENA_START_X+(2*2))' in logic
assert '#define MAP15_GATE_RIGHT_X (ARENA_END_X-(2*2))' in logic
assert 'MAP15_GATE_TOP_EMPTY_Y' not in logic
assert 'MAP15_GATE_BOTTOM_EMPTY_Y' not in logic
assert rows[1][7]=='GATE_BLUE_TOP'
assert rows[9][7]=='GATE_EMPTY_BOTTOM'
assert rows[5][2]=='GATE_BLUE_LEFT'
assert rows[5][12]=='GATE_EMPTY_RIGHT'
assert 'if(bframe>3U) bframe=3U;' in logic
assert 'return (anim&1)?MAGNET_LEFT_1:MAGNET_LEFT_0;' in logic
assert 'return (anim&1)?MAGNET_RIGHT_1:MAGNET_RIGHT_0;' in logic
assert 'bomb_throw_mid[b]=MAGNET_GRACE_MARK;' in logic
assert 'bomb_throw_mid[b]==MAGNET_GRACE_MARK && p==bomb_owner[b]' in logic
print('PASS: MAGNETRON restores both authored side-magnet animations at the exact Mode3 tile-ID ceiling')
print('PASS: MAP16 trades one intermediate soft-block dissolve stage for the four flash tiles needed by the magnet frames')
