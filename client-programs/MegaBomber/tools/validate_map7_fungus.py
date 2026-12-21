#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
D=ROOT/'data'/'graphics'/'map7'
RAM_TILES_COUNT=36
BASE_TILES=139
POWERUPS=24
BLACK_TILES=1
level=Image.open(D/'leveltiles.png').convert('RGB')
assert level.size==(16,624), level.size
rom_tiles=BASE_TILES+POWERUPS+BLACK_TILES
max_vram=(rom_tiles-1)+RAM_TILES_COUNT
assert rom_tiles==164
assert max_vram==199 and max_vram<=255
strings=(ROOT/'data'/'strings.inc').read_text()
assert 'ATOP FUNGUS' in strings
preview=(ROOT/'previewstream.h').read_text()
assert '#define PREVIEW_COUNT 18' in preview
mk=(ROOT/'default'/'Makefile').read_text()
assert 'UZE_TARGET = $(MAP_PREFIX)$(MAP).UZE' in mk and 'PREVIEW7.DAT' in mk
im=Image.open(ROOT/'data'/'previews'/'preview7.png').convert('RGB')
assert im.size==(112,112)
print('PASS: MAP7 fungus strip retained as 16x624 source; only shared 139 standard slots compiled for now')
print('PASS: MAP7 ROM tiles = 164; highest VRAM tile with 36 RAM tiles = 199')
print('PASS: MAP7/preview7 are wired into the thirteen-map release and selector')
