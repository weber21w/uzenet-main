#!/usr/bin/env python3
"""Static regression checks for pass257 / MAP25 FOREST MAZE."""
from pathlib import Path
from PIL import Image
import hashlib,re
R=Path(__file__).resolve().parents[1]
M=R/'data'/'graphics'/'map25'

# Exact pixel-art source assembled in-chat: original 16x640 strip plus twelve
# true 8x8 rock parts, no rescaling/interpolation.
png=M/'leveltiles.png'
im=Image.open(png)
assert im.size==(16,688), im.size
assert hashlib.sha256(png.read_bytes()).hexdigest()=='419e035670196bf1319b937b929a8c27736961025d191045689a5e80ed42f0b9'

# Ten dissolve frames and one 16-tile contiguous wall bank (4 common + 12 extra).
to=(M/'tileoffsets.inc').read_text()
assert '#define BLOCK_END BLOCK_START+43' in to
assert '#define WALL_END WALL_START+15' in to
assert '#define FOREST_ROCK_START WALL_START' in to
assert '#define FIRE_START WALL_END+1' in to
assert '#define NUM_SPECIAL_TILES 0' in to

# Authored maze: preserve the supplied 11x9 Bomberman '94 interior topology,
# with two symmetric inserted columns that only lengthen horizontal links.
mt=(M/'map.inc').read_text()
body=re.search(r'GameMaps\[\].*?\{(.*?)\};',mt,re.S).group(1)
rows=[]
for line in body.splitlines():
    line=line.strip()
    if line:
        rows.append([x.strip() for x in line.rstrip(',').split(',')])
assert len(rows)==11 and all(len(r)==15 for r in rows)
assert sum(t=='P' for r in rows for t in r)==4
expected=[
'...............',
'.#.####.#..###.',
'........#......',
'.###..#.####.#.',
'.#.........#...',
'.#.#..#.#..#.#.',
'...#.........#.',
'.#.####.#..###.',
'......#........',
'.###..#.####.#.',
'...............',
]
actual=[''.join('#' if t=='W' else '.' for t in r) for r in rows]
assert actual==expected,(actual,expected)
# The source art contains no T/cross rock variants; the authored extension must
# retain degree<=2 topology so every wall maps to an extracted source shape.
supported={0,1,2,3,4,5,6,8,9,10,12}
for y,row in enumerate(rows):
    for x,t in enumerate(row):
        if t!='W': continue
        m=0
        if y and rows[y-1][x]=='W': m|=1
        if y+1<len(rows) and rows[y+1][x]=='W': m|=2
        if x and row[x-1]=='W': m|=4
        if x+1<len(row) and row[x+1]=='W': m|=8
        assert m in supported,(x,y,m)

logic=(R/'logic.h').read_text()
assert 'static const u16 Map25RockPacked[16] PROGMEM' in logic
assert 'Map25DrawRockCell(x,y);' in logic
assert '(EXPLODETIME-1U-bomb_timer[b])/3U' in logic and 'if(bframe>9U) bframe=9U' in logic
# No MAP25 restoration branch: hard rocks never need to be reconstructed and
# ordinary destructible cells restore to floor through the generic path.
restore=re.search(r'void RestoreMapTile\(u8 x, u8 y\)\{(.*?)\n\}',logic,re.S).group(1)
assert '#elif MAP == 25' not in restore

mi=(R/'data'/'graphics'/'mapincludes.inc').read_text()
vm=(R/'kernel'/'videoMode3'/'videoMode3.c').read_text()
assert '#elif MAP == 25' in mi and 'map25/tileoffsets.inc' in vm
assert 'valid: 0..26' in mi and 'valid: 0..26' in vm

bundle=(R/'bundle.h').read_text(); preview=(R/'previewstream.h').read_text(); boot=(R/'bootfs.c').read_text()
builder=(R/'tools'/'build_uze_bundle.py').read_text(); make=(R/'default'/'Makefile').read_text()
assert '#define MB_BUNDLE_MAP_COUNT          27U' in bundle
assert '#define MB_BUNDLE_PREVIEW_COUNT      27U' in bundle
assert '#define PREVIEW_COUNT 27' in preview
assert 'MAP_COUNT = 27' in builder and 'PREVIEW_COUNT = 27' in builder and '"FOREST MAZE"' in builder
assert '#define MB_FS_STATE_ADDR 0xCC00U' in boot
assert '#define MB_CACHE_LAYOUT_ID     23U' in boot and '#define MB_CACHE_LAYOUT_ID     19U' in boot
assert 0x2000+27*1536+5*512==0xCC00
for tok in ('MAP=25 single','PREV25.DAT','preview25.png','../data/graphics/map25/leveltiles.png'):
    assert tok in make,tok

strings=(R/'data'/'strings.inc').read_text()
assert '"FOREST MAZE\\0"' in strings
print('PASS: MAP25 FOREST MAZE uses the exact 16x688 pixel source, ten 3-tick dissolve frames, and a 16-part deduplicated hard-rock bank')
print('PASS: the 15x11 authored maze preserves the supplied Bomberman 94 interior topology and extends two horizontal spans without introducing unsupported T/cross rocks')
print('PASS: frontend/container expands to 27 maps/previews and BootFS state moves to 0xCC00')
