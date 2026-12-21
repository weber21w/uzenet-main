#!/usr/bin/env python3
from pathlib import Path
import re
R=Path(__file__).resolve().parents[1]
m=(R/'data/graphics/map2/map.inc').read_text(); l=(R/'logic.h').read_text(); vm=(R/'kernel/videoMode3/videoMode3.c').read_text(); rm=(R/'rendermisc.h').read_text()
body=re.search(r'const char IglooMap\[\].*?=\s*\{(.*?)\};',m,re.S)

gm=re.search(r'const char GameMaps\[\] PROGMEM = \{(.*?)\n\};',m,re.S)
assert gm
rows=[]
for line in gm.group(1).splitlines():
    vals=[v.strip() for v in line.strip().rstrip(',').split(',') if v.strip()]
    if vals: rows.append(vals)
assert len(rows)==11 and all(len(r)==15 for r in rows)
for x,y in ((1,1),(3,1),(1,3)):
    assert rows[y][x]=='W', f'IGLOOS hardblock {(x,y)} missing: {rows[y][x]}'
assert body
ids=[int(x) for x in re.findall(r'IG\+(\d+)',body.group(1))]
assert len(ids)==36 and sorted(ids)==list(range(36))
for s in (
    '#define MAP12_IGLOO1_DRAW_X 6', '#define MAP12_IGLOO1_DRAW_Y 6', '#define MAP12_IGLOO1_LOGIC_X 6', '#define MAP12_IGLOO1_LOGIC_Y 6',
    '#define MAP12_IGLOO2_DRAW_X 18', '#define MAP12_IGLOO2_DRAW_Y 10', '#define MAP12_IGLOO2_LOGIC_X 18', '#define MAP12_IGLOO2_LOGIC_Y 10',
    'static u8 igloo_under[MAP12_IGLOO_UNDER_COUNT]', 'Map12RestoreSubTile', 'Map12VisualTileAt',
): assert s in l, s
for s in ('(1<<4)|2','(2<<4)|10','(8<<4)|2','(9<<4)|10','(5<<4)|7'):
    assert s in m, s
assert 'BotFieldX((u8)(pos&15))' in l and 'BotFieldY((u8)(pos>>4))' in l
assert 'unsigned char bx=g?18:6;' in vm and 'unsigned char by=g?10:6;' in vm
assert 'static unsigned char foreground_gameplay_active;' in vm
assert 'if(!foreground_gameplay_active)' in vm
assert 'if(!foreground_gameplay_active)' in vm
assert 'if(rel<16U)' in rm and 'return WALL_START;' in rm
print('PASS: MAP2 IGLOO geometry, requested hardblocks, crack coordinates, collision and aligned foreground origins agree')
