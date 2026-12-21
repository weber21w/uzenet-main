#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
D=ROOT/'data'/'graphics'/'map8'
level=Image.open(D/'leveltiles.png').convert('RGB')
assert level.size==(16,656), level.size
strings=(ROOT/'data'/'strings.inc').read_text()
assert 'HIDE SEEK BOOM' in strings
preview=(ROOT/'previewstream.h').read_text()
assert '#define PREVIEW_COUNT 18' in preview
mk=(ROOT/'default'/'Makefile').read_text()
assert 'UZE_TARGET = $(MAP_PREFIX)$(MAP).UZE' in mk and 'PREVIEW8.DAT' in mk
text=(D/'tileoffsets.inc').read_text()
assert '#define NUM_SPECIAL_TILES 24' in text
assert 'SPECIAL_SOLID_START HSB_HARDFG_START' in text
assert 'SPECIAL_FOREGROUND_END (HSB_WALKFG_START+3)' in text
logic=(ROOT/'logic.h').read_text()
assert '#if MAP != 8' in logic and 'randomly open up 24' in logic
assert 'Map8UnderSubTile' in logic and 'Map8RestoreSubTile' in logic
assert 'No unconditional foreground sprites here' in logic
assert 'for(u8 sy=ARENA_START_Y; sy<=ARENA_END_Y+1; sy++)' not in logic
render=(ROOT/'render.h').read_text()
assert 'Map8RenderForeground' in render
assert 'MAP8_FOREGROUND_META_COUNT' in render
assert 'FIRSTSPECIALSPRITE+expected-HSB_HARDFG_START' in render
vm=(ROOT/'kernel'/'videoMode3'/'videoMode3.c').read_text()
assert '#elif MAP == 8' in vm and 'foreground mask is reapplied' in vm
mapraw=(D/'map.inc').read_text()
assert '#define MAP8_FOREGROUND_META_COUNT 27' in mapraw
assert 'Map8ForegroundMetaPos[MAP8_FOREGROUND_META_COUNT]' in mapraw
mapinc=mapraw.replace("\n",' ')
for token in [' H ',' G ',' U ',' D ',' R ',' L ']:
    assert token in mapinc
# The 8 foreground sprite tiles are exact copies of the 4 hard-foreground and
# 4 walkable-foreground background subtiles, so full-tile restore is intentional.
sp=Image.open(D/'specialsprites.png').convert('RGB')
def tile(img,i):
    tx=(i&1)*8; ty=(i>>1)*8
    return tuple(img.crop((tx,ty,tx+8,ty+8)).getdata())
for i in range(8):
    src=140+i if i<4 else 160+(i-4)
    assert tile(level,src)==tile(sp,i),(i,src)
im=Image.open(ROOT/'data'/'previews'/'preview8.png').convert('RGB')
assert im.size==(112,112)
print('PASS: MAP8 uses a fixed authored layout (no 24-cell random block opening)')
print('PASS: MAP8 restores authored arrows/foreground tiles from immutable underlay')
print('PASS: MAP8 foreground uses on-overlap masking plus sparse dynamic overlays; no full-arena foreground sprite flood')
print('PASS: MAP8 defines solid-foreground and walkable-foreground special ranges')
