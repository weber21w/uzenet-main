#!/usr/bin/env python3
from pathlib import Path
import re
R=Path(__file__).resolve().parents[1]

def rows_for(mapno, names):
    s=(R/f'data/graphics/map{mapno}/map.inc').read_text()
    body=re.search(r'const char GameMaps\[\].*?=\s*\{(.*?)\};',s,re.S).group(1)
    toks=re.findall(r'\b(?:'+names+r')\b',body)
    assert len(toks)==15*11,(mapno,len(toks))
    return [toks[y*15:(y+1)*15] for y in range(11)]

# ANCIENT CASTLE: restore the missing center lattice wall.
r=rows_for(26,'F|B|W|Q|P')
assert r[5][7]=='W',r[5]

# DECKED OUT: these four cells are open deck, not hardblocks.
r=rows_for(21,'F|D|P')
for x,y in ((4,4),(4,6),(10,4),(10,6)):
    assert r[y][x]=='F',(x,y,r[y][x])

# PYRAMID PANIC: extend the three long right-hand runs left by one so the
# widened conversion does not leave a long two-metatile-wide battle corridor.
r=rows_for(28,'F|B|W|N|P')
for x,y in ((10,3),(10,5),(10,7)):
    assert r[y][x]=='W',(x,y,r[y][x])

# MAGNETRON: after dropping one stored dissolve metatile, WALL_START moved to
# 24. Never hardcode the old 28 (which is now FIRE_START).
m16=(R/'data/graphics/map16/map.inc').read_text()
o16=(R/'data/graphics/map16/tileoffsets.inc').read_text()
d16=(R/'data/graphics/map16/defines.inc').read_text()
assert '#define W WALL_START // hard wall' in m16
assert '#define WALL_START BLOCK_END+1' in o16
assert '#define FIRE_START WALL_END+1' in o16
assert '#define NUMSPECIALTILES 64' in d16
for name in ('GATE_EMPTY_TOP','GATE_EMPTY_BOTTOM','GATE_EMPTY_LEFT','GATE_EMPTY_RIGHT',
             'GATE_BLUE_TOP','GATE_BLUE_BOTTOM','GATE_BLUE_LEFT','GATE_BLUE_RIGHT',
             'GATE_RED_TOP','GATE_RED_BOTTOM','GATE_RED_LEFT','GATE_RED_RIGHT'):
    assert name in o16

# Result presentation: panel must sit at least 66 fields and finish FadeIn
# before trophy motion. Later passes replaced whole-tile bounce holds with a
# one-frame pixel compositor, so preserve the delay rather than stale pacing.
g=(R/'gui.h').read_text()
assert '#define RESULT_TROPHY_INTRO_FRAMES 66U' in g
assert 'while(intro_hold<RESULT_TROPHY_INTRO_FRAMES || fadeActive)' in g
assert 'ResultTrophyPixelFrame' in g and 'WaitVsync(1);' in g
print('PASS: MAP26 center wall, MAP21 stray-wall removals, MAP28 narrowed right corridor, MAP16 wall/special-bank fix, and delayed trophy entrance are present')
