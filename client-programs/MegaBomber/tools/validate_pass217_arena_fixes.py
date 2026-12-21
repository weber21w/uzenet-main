#!/usr/bin/env python3
from pathlib import Path
import re

ROOT=Path(__file__).resolve().parents[1]
logic=(ROOT/'logic.h').read_text()
input_h=(ROOT/'input.h').read_text()
map6=(ROOT/'data/graphics/map6/map.inc').read_text()

# STRANGE LOOP must use the established short transport effect, not TELEPORT2.
seg=logic[logic.index("#elif MAP == 13", logic.index("void LevelSpecial")):]
seg=seg[:seg.index("#elif MAP == 11")]
assert 'EX_SFX_NR(MB_SFX_TELEPORT);' in seg
assert 'EX_SFX_NR(MB_SFX_TELEPORT2);' not in seg

# NONSTOP sliding applies only to living arena bombers. Ghosts explicitly clear
# their slide bit and use the ordinary controller->MOVE mapping.
ns=input_h[input_h.index('#if MAP == 17'):input_h.index('#else', input_h.index('#if MAP == 17'))]
assert 'if(player_attrb2[i] & GHOST)' in ns
assert 'nonstop_slide_mask&=(u8)~(1u<<i);' in ns
assert 'u8 dir=BotPadDir(padstate[i]);' in ns
assert 'nonstop_slide_mask|=(u8)(1u<<i)' in ns
assert ns.index('if(player_attrb2[i] & GHOST)') < ns.index('nonstop_slide_mask|=(u8)(1u<<i)')

# SEESAW starts with all four 3-cell footprints forced to floor before random
# soft-block opening and before the visual overlay is drawn.
load=logic[logic.index('void LoadLevel'):logic.index('u8 player_max_bombs')]
assert '#elif MAP == 6' in load
assert 'for(u8 g=0;g<MAP5_SEESAW_COUNT;g++)' in load
for n in ('SetMapTile(sx,   sy,FLOOR_START);','SetMapTile(sx+2,sy,FLOOR_START);','SetMapTile(sx+4,sy,FLOOR_START);'):
    assert n in load
assert load.index('SEESAW mechanisms occupy three gameplay cells each') < load.index('//Now randomly open up 24 of the blocked spaces')

# Also verify the authored MAP6 cells beneath the four seesaws are floor.
m=re.search(r'const char GameMaps\[\] PROGMEM = \{(.*?)\n\};',map6,re.S)
assert m
rows=[]
for line in m.group(1).splitlines():
    line=line.strip()
    if not line or line.startswith('/*') or line.startswith('//'): continue
    vals=[x.strip() for x in line.rstrip(',').split(',') if x.strip()]
    if vals: rows.append(vals)
assert len(rows)==11 and all(len(r)==15 for r in rows)
for ry in (2,8):
    for x0 in (2,10):
        assert rows[ry][x0:x0+3]==['F','F','F'], (ry,x0,rows[ry][x0:x0+3])

# MANIC MINECART: resting bombs are cell-aligned.  After the ride-side
# offset increment the cart overlaps the next 16x16 route cell immediately,
# so the compact next-cell test is equivalent to the old rectangle test.
assert 'void MinecartTriggerRestingBombs(u8 c)' in logic
mh=logic[logic.index('void MinecartTriggerRestingBombs(u8 c)'):logic.index('void MinecartUpdateOne(u8 c)')]
for n in (
    'u8 tx=m->x,ty=m->y;',
    'u8 dir=MinecartTravelDir(c);',
    'bomb_state[b]&(MOVE|THROWN|CARRIED|EXPLODE)',
    'if(bomb_x[b]==tx && bomb_y[b]==ty)',
    'bomb_timer[b]=EXPLODETIME-1;',
    'bomb_state[b]=EXPLODE;',
    'BotDangerQueueBomb(b);',
): assert n in mh, n
ride=logic[logic.index('void MinecartUpdateOne(u8 c)'):logic.index('void MinecartUpdate(void)')]
assert 'MinecartTriggerRestingBombs(c);' in ride

# For 16x16-aligned cells, one pixel of movement toward an adjacent cell is
# the first instant of overlap.  The compact test intentionally targets that
# adjacent route cell after the offset has advanced.
def overlap(cx,bx): return cx < bx+16 and cx+16 > bx
assert not overlap(0,16)
assert overlap(1,16)

print('PASS: STRANGE LOOP uses the short TELEPORT transport SFX')
print('PASS: NONSTOP slide persistence is disabled for ghost bombers')
print('PASS: SEESAW clears all four three-cell mechanism footprints before round start')
print('PASS: MANIC MINECART detonates resting bombs with compact aligned-cell overlap')
