#!/usr/bin/env python3
"""Static regression checks for pass254 / MAP22 CURVEBOMB."""
from pathlib import Path
import re
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
M22 = ROOT / 'data' / 'graphics' / 'map22'

# The user-authored canonical source is a 16 px-wide strip of forty 16x16 cells.
with Image.open(M22 / 'leveltiles.png') as im:
    assert im.size == (16, 640), f'unexpected CURVEBOMB source size {im.size}; expected 16x640'

# CURVEBOMB arrows are normal flash-backed level tiles, not RAM-tile art.
off = (M22 / 'tileoffsets.inc').read_text()
assert '#define NUM_SPECIAL_TILES 16' in off
for name, delta in (
    ('CURVE_ARROW_UP', 0), ('CURVE_ARROW_DOWN', 4),
    ('CURVE_ARROW_LEFT', 8), ('CURVE_ARROW_RIGHT', 12),
):
    assert f'#define {name}' in off
assert 'RAM_TILES_COUNT' not in off and 'ram_tiles' not in off.lower()
assert not any('ram_tile' in p.name.lower() for p in M22.iterdir())

# Parse the fixed arena and follow every arrow to its next redirect.
map_text = (M22 / 'map.inc').read_text()
m = re.search(r'const char GameMaps\[\] PROGMEM\s*=\s*\{(.*?)\};', map_text, re.S)
assert m, 'could not parse CURVEBOMB GameMaps[]'
tokens = [t.strip() for t in m.group(1).replace('\n', '').split(',') if t.strip()]
assert len(tokens) == 15 * 11, f'expected 165 map cells, got {len(tokens)}'
rows = [tokens[y*15:(y+1)*15] for y in range(11)]
arrows = {'AU': (0, -1), 'AD': (0, 1), 'AL': (-1, 0), 'AR': (1, 0)}
assert sum(tokens.count(a) for a in arrows) == 21, 'CURVEBOMB must contain its connected inward routes'
assert tokens.count('P') == 4, 'CURVEBOMB must retain four player starts'
assert sum(rows[y][x] in arrows for x,y in ((0,0),(14,0),(0,10),(14,10)))==3
next_arrow={}
for y in range(11):
    for x in range(15):
        a = rows[y][x]
        if a in arrows:
            dx, dy = arrows[a]
            nx, ny = x + dx, y + dy
            while True:
                assert 0 <= nx < 15 and 0 <= ny < 11, f'arrow at ({x},{y}) has no next arrow'
                assert rows[ny][nx] not in ('W','B'), f'blocked arrow route at ({nx},{ny})'
                if rows[ny][nx] in arrows:
                    next_arrow[x,y]=(nx,ny)
                    break
                nx+=dx; ny+=dy
for start in next_arrow:
    seen=set(); node=start
    while node not in seen:
        seen.add(node); node=next_arrow[node]
    assert node in {(6,4),(8,4),(8,6),(6,6)}, f'route fails to converge inward: {start}'

logic = (ROOT / 'logic.h').read_text()
# Everyone starts with kick on this stage.
assert '#if MAP == 22' in logic
assert 'mb_pl[i].attrb|=BOOT;' in logic
# The normal kick-drop probability band is replaced on MAP22; no redundant kick icon can spawn there.
kick_band = re.search(r'else if\(t < KICKCHANCE\)\{(.*?)\n\s*\}', logic, re.S)
assert kick_band and '#if MAP == 22' in kick_band.group(1)
assert 'if(po==12) po=16;' in kick_band.group(1)
# Redirect applies both when a bomb is kicked while already on an arrow and while moving across arrows.
assert logic.count('CurvebombArrowDir(mb_bm[b].x,mb_bm[b].y)') >= 2
assert 'u8 curvedir=CurvebombArrowDir(mb_bm[i].x,mb_bm[i].y);' in logic
assert 'static inline void CurvebombRestoreSubTile' in logic

# Frontend/bundle integration retains MAP22 in the current 29-map roster.
assert '#define PREVIEW_COUNT 29' in (ROOT / 'previewstream.h').read_text()
assert 'CURVEBOMB' in (ROOT / 'data' / 'strings.inc').read_text()
builder = (ROOT / 'tools' / 'build_uze_bundle.py').read_text()
assert 'MAP_COUNT = 29' in builder and 'PREVIEW_COUNT = 29' in builder and '"CURVEBOMB"' in builder
make = (ROOT / 'default' / 'Makefile').read_text()
assert 'MBRMAP$(n).UZE' in make and 'PREV22.DAT' in make and '../data/graphics/map22/leveltiles.png' in make
assert (ROOT / 'data' / 'previews' / 'preview22.png').is_file()
assert (ROOT / 'default' / 'PREV22.DAT').is_file()

print('PASS: CURVEBOMB has 21 linked arrows, three corner entries, clear routes converging on the inner loop, and innate BOOT')
