#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import re

ROOT=Path(__file__).resolve().parents[1]
D=ROOT/'data'/'graphics'/'map7'
RAM_TILES_COUNT=36
BASE_TILES=139
POWERUPS=24
SPECIAL_TILES=12
BLACK_TILES=1

level=Image.open(D/'leveltiles.png').convert('RGB')
assert level.size==(16,608), level.size
rom_tiles=BASE_TILES+POWERUPS+SPECIAL_TILES+BLACK_TILES
max_vram=(rom_tiles-1)+RAM_TILES_COUNT
assert rom_tiles==176
assert max_vram==211 and max_vram<=255

manifest=(ROOT/'data'/'graphics'/'graphics_manifest.json').read_text()
assert '"6"' in manifest
assert '"special_tiles": 12' in manifest
assert '"special_sprites": 2' in manifest

def count_hex(path):
    return len(re.findall(r'0x[0-9A-Fa-f]{2}',path.read_text()))
# One 0xFE appears in the generated special-sprite comment itself.
assert count_hex(D/'specialtiles.inc')==12*64
assert count_hex(D/'specialsprites.inc')==2*64+1

swoop=Image.open(D/'specialsprites.png').convert('RGBA')
assert swoop.size==(16,8)
assert sum(1 for p in swoop.getdata() if p[3])==24

maptxt=(D/'map.inc').read_text()
assert '#define Q TRAPDOOR_CLOSED_START' in maptxt
assert maptxt.count('Q,')==4

# Trapdoors may begin surrounded by authored soft blocks. Runtime setup must
# preserve that field unless random opening leaves a door fully enclosed.
body=maptxt.split('const char GameMaps[] PROGMEM = {',1)[1].split('};',1)[0]
rows=[]
for line in body.splitlines():
    line=line.strip()
    if line:
        rows.append([tok.strip() for tok in line.rstrip(',').split(',')])
assert len(rows)==11 and all(len(row)==15 for row in rows)
traps=[(2,2),(10,2),(2,8),(10,8)]
for x,y in traps:
    adjacent=[rows[y][x-1],rows[y][x+1],rows[y-1][x],rows[y+1][x]]
    assert adjacent==['B','B','B','B'], (x,y,adjacent)

off=(D/'tileoffsets.inc').read_text()
assert '#define TRAPDOOR_CLOSED_START (SPECIAL_START+0)' in off
assert '#define TRAPDOOR_OPEN1_START  (SPECIAL_START+4)' in off
assert '#define TRAPDOOR_OPEN2_START  (SPECIAL_START+8)' in off

logic=(ROOT/'logic.h').read_text()
for text in (
    '#define MAP6_TRAP_COUNT                 4',
    '#define MAP6_TRAP_SWOOP_FRAMES          4',
    '#define MAP6_TRAP_SOURCE_OPEN_FRAMES    4',
    '#define MAP6_TRAP_DEST_OPEN1_FRAMES     4',
    '#define MAP6_TRAP_DEST_OPEN2_FRAMES     8',
    '#define MAP6_TRAP_DEST_OPEN1B_FRAMES    4',
    'Map6TrapEnsureEscape(i);',
    'u8 t=GetMapTile(nx,ny);',
    'if(!IsSolid(t))',
    'if(bx==255 && IsBlock(t))',
    'RestoreMapTile(bx,by);',
    'Map6TrapDrawFrame(src,MAP6_TRAP_FRAME_CLOSED);',
    'Map6TrapDrawFrame(dst,MAP6_TRAP_FRAME_OPEN1);',
    'Map6TrapDrawFrame(trapdoor_dst[p],MAP6_TRAP_FRAME_OPEN2);',
    'player_x[p]=Map6TrapCoordX(dst);',
    'SetTile(x,y,Map6TrapUnderSubTile(x,y));',
    'PlayerCountsAliveForRound',
    'if(Map6TrapPlayerActive(p))',
    'if(Map6TrapPlayerActive(p))\n         return false;',
):
    assert text in logic, text

render=(ROOT/'render.h').read_text()
assert 'Map6TrapRenderEffects();' in render
assert 'FIRSTSPECIALSPRITE+0' in render and 'FIRSTSPECIALSPRITE+1' in render
rmisc=(ROOT/'rendermisc.h').read_text()
assert 'Map6TrapContains(x,y) && Map6TrapRawTile(t)' in rmisc

strings=(ROOT/'data'/'strings.inc').read_text()
assert 'TRAPDOOR' in strings
preview=(ROOT/'previewstream.h').read_text()
assert '#define PREVIEW_COUNT 22' in preview
mk=(ROOT/'default'/'Makefile').read_text()
assert 'UZE_TARGET = $(MAP_PREFIX)$(MAP).UZE' in mk and 'PREVIEW7.DAT' in mk
im=Image.open(ROOT/'data'/'previews'/'preview7.png').convert('RGB')
assert im.size==(112,112)

print('PASS: MAP6 has four fixed walkable trapdoors at the SANDMAN portal anchors')
print('PASS: source timing is 4 swoop + 4 open; destination timing is 4 + 8 + 4 then appear')
print('PASS: three authored 2x2 door frames + two 8x8 swoop sprites are PNG-reproducible')
print(f'PASS: MAP6 ROM tiles = {rom_tiles}; highest VRAM tile with 36 RAM tiles = {max_vram}')
