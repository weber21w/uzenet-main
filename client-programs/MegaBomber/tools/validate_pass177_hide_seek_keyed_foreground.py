#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
import json
ROOT=Path(__file__).resolve().parents[1]
D=ROOT/'data'/'graphics'/'map9'
manifest=json.loads((ROOT/'data'/'graphics'/'graphics_manifest.json').read_text())
assert manifest['maps']['9']['special_sprites']==0
assert manifest['maps']['9']['foreground_masks']==4
assert (D/'specialsprites.inc').read_text().count('/* tile ')==0
assert '#include "map9/foreground.inc"' in (ROOT/'data'/'graphics'/'mapincludes.inc').read_text()
render=(ROOT/'render.h').read_text()
assert 'Map8RenderForeground' not in render
assert '#elif MAP == 9' in render and 'MaskTileRows(' in render
vm=(ROOT/'kernel'/'videoMode3'/'videoMode3.c').read_text()
for token in ('Map8PrepareAlignedForeground','Map8OverlayAlignedForeground','Map8ForegroundTileForAddr','foreground_gameplay_active'):
    assert token in vm
assert 'Map8OverlayAlignedForeground(foreground_prepared_end);' in vm
assert 'MAP != 2 && MAP != 3 && MAP != 9' in vm
assert 'if(base!=HSB_WALKFG_START)' in vm
fg=Image.open(D/'foreground.png').convert('RGB')
assert fg.size==(16,16)
KEY=(228,0,255)
px=list(fg.getdata())
assert KEY in px and any(p!=KEY for p in px)
rm=(ROOT/'rendermisc.h').read_text()
assert '#elif MAP == 9 || MAP == 27' in rm and 'SPR_FRONT_LAYER' in rm
print('PASS: HIDE SEEK BOOM compiles zero vegetation sprites and four keyed walkable-leaves masks')
print('PASS: solid leaves need no foreground overlay; airborne bombs remain above the keyed foliage')
