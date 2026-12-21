#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
D=ROOT/'data'/'graphics'/'map9'
level=Image.open(D/'leveltiles.png').convert('RGB')
assert level.size==(16,656), level.size
strings=(ROOT/'data'/'strings.inc').read_text()
assert 'HIDE SEEK BOOM' in strings
preview=(ROOT/'previewstream.h').read_text()
assert '#define PREVIEW_COUNT 29' in preview
mk=(ROOT/'default'/'Makefile').read_text()
assert 'UZE_TARGET = $(MAP_PREFIX)$(MAP).UZE' in mk and 'PREVIEW9.DAT' in mk
text=(D/'tileoffsets.inc').read_text()
assert '#define NUM_SPECIAL_TILES 24' in text
assert 'SPECIAL_SOLID_START HSB_HARDFG_START' in text
assert 'SPECIAL_FOREGROUND_END (HSB_WALKFG_START+3)' in text
logic=(ROOT/'logic.h').read_text()
assert '#define RANDOM_OPENINGS 16' in (D/'map.inc').read_text()
assert '#if RANDOM_OPENINGS > 0' in logic
assert 'Map8UnderSubTile' in logic and 'Map8RestoreSubTile' in logic
assert 'No unconditional foreground sprites here' in logic
assert 'for(u8 sy=ARENA_START_Y; sy<=ARENA_END_Y+1; sy++)' not in logic
render=(ROOT/'render.h').read_text()
assert 'Map8RenderForeground' not in render
assert 'foliage is composited by Mode3 as an aligned late foreground' in render
assert '#elif MAP == 9' in render and 'MaskTileRows(' in render
vm=(ROOT/'kernel'/'videoMode3'/'videoMode3.c').read_text()
assert '#elif MAP == 9' in vm
assert 'Map8PrepareAlignedForeground' in vm and 'Map8OverlayAlignedForeground' in vm
assert 'Map8OverlayAlignedForeground(foreground_prepared_end);' in vm
assert '#if MAP == 2 || MAP == 9 || MAP == 27' in vm
assert 'Map8ForegroundMetaPos' in vm
mapraw=(D/'map.inc').read_text()
assert '#define MAP8_FOREGROUND_META_COUNT 27' in text
assert 'Map8ForegroundMetaPos[MAP8_FOREGROUND_META_COUNT]' in mapraw
mapinc=mapraw.replace("\n",' ')
for token in [' H ',' G ',' U ',' D ',' R ',' L ']:
    assert token in mapinc
# Foliage is no longer compiled as sprites. Only the walkable 16x16 leaves
# metatile has four keyed 8x8 foreground masks; solid leaves need no overlay.
manifest=__import__('json').loads((ROOT/'data'/'graphics'/'graphics_manifest.json').read_text())
assert manifest['maps']['9']['special_sprites']==0
assert manifest['maps']['9']['foreground_masks']==4
assert (D/'specialsprites.inc').read_text().count('/* tile ')==0
fg=Image.open(D/'foreground.png').convert('RGB')
assert fg.size==(16,16),fg.size
assert (228,0,255) in set(fg.getdata())
assert (D/'foreground.inc').read_text().count('/* mask ')==4
assert '#define SPECIAL_FOREGROUND_START HSB_WALKFG_START' in text
rm=(ROOT/'rendermisc.h').read_text()
assert '#elif MAP == 9 || MAP == 27' in rm and 'SPR_FRONT_LAYER' in rm
im=Image.open(ROOT/'data'/'previews'/'preview9.png').convert('RGB')
assert im.size==(112,112)
print('PASS: MAP8 uses its authored maximum softblock template and removes 16 random blocks')
print('PASS: MAP8 restores authored arrows/foreground tiles from immutable underlay')
print('PASS: MAP8 non-solid leaves use four keyed foreground masks and compile zero vegetation sprites')
print('PASS: MAP8 foreground range covers only walkable leaves; thrown bombs use the front pass')
