#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
render=(R/'render.h').read_text()
vm=(R/'kernel/videoMode3/videoMode3.c').read_text()
assert 'Map1RenderForeground' not in render
assert 'PutSprite(sx<<3,sy<<3,FIRSTSPECIALSPRITE+f' not in render
assert 'Map1PrepareAlignedForeground' in vm
assert 'Map1FgPos[26]' in vm
assert 'Map1OverlayAlignedForeground' in vm
assert 'ram_tiles_restore[r].tileIndex' in vm
assert 'MaskRamTile(r,visual);' in vm
assert '#if MAP == 2' in render and 'MaskTileRows(' in render
print('PASS: MAP1 igloo foreground uses aligned tile masks, not foreground sprites')
