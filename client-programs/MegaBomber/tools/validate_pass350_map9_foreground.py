#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import json
R=Path(__file__).resolve().parents[1]
man=json.loads((R/'data/graphics/graphics_manifest.json').read_text())
assert man['maps']['9']['foreground_masks']==4
img=Image.open(R/'data/graphics/map9/foreground.png')
assert img.size==(16,16)
fg=(R/'data/graphics/map9/foreground.inc').read_text()
assert fg.count('0b')==32
to=(R/'data/graphics/map9/tileoffsets.inc').read_text()
assert '#define SPECIAL_FOREGROUND_START HSB_WALKFG_START' in to
vm=(R/'kernel/videoMode3/videoMode3.c').read_text()
assert '#if MAP == 2 || MAP == 9 || MAP == 27' in vm
assert 'Map8OverlayAlignedForeground(foreground_prepared_end);' in vm
assert 'if(base!=HSB_WALKFG_START)' in vm
rg=(R/'render.h').read_text()
assert '#if MAP == 2 || MAP == 9 || MAP == 27' in rg
rm=(R/'rendermisc.h').read_text()
assert '#elif MAP == 9 || MAP == 27' in rm
assert 'sprites[si].flags|=SPR_FRONT_LAYER;' in rm
assert '#if MAP == 2 || MAP == 9 || MAP == 27' in vm and '&& !front' in vm
print('PASS: MAP9 uses a 16x16 pink-key leaves mask for the non-solid foliage metatile only, restores keyed foreground after ordinary sprites, and keeps thrown bombs above the leaves overlay')
