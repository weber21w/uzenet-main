#!/usr/bin/env python3
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
vm=(ROOT/'kernel/videoMode3/videoMode3.c').read_text()
rm=(ROOT/'render.h').read_text()
assert 'Map1PrepareAlignedForeground(sprite_tile_limit)' in vm
assert 'Map1OverlayAlignedForeground(foreground_prepared_end);' in vm
assert 'for(unsigned char r=ram_tiles_reserved;r<free_tile_index;r++)' in vm
assert 'ram_tiles_restore[r].tileIndex' in vm
assert 'ram_tiles_restore[r].addr' in vm
assert 'MaskRamTile(r,visual);' in vm
assert 'if(!sprite_pass && front)' in vm and 'if(sprite_pass && !front)' in vm
assert vm.index('Map1OverlayAlignedForeground(foreground_prepared_end);') < vm.index('if(!sprite_pass && front)')
# MAP1 must no longer re-mask after each normal sprite blit.
post=vm[vm.index('BlitSprite4bpp(i,bt'):vm.index('//restore BG tiles')]
assert '#if MAP == 2 || MAP == 9 || MAP == 27' in post
assert 'MAP == 1 || MAP == 2\n\tif(!front && tile >= SPECIAL_FOREGROUND_START' not in post
assert 'late ram_tiles_restore[] pass' in rm
print('PASS: MAP1 composites normal sprites, overlays aligned IGLOO foreground once via ram_tiles_restore[], then composites front-layer thrown bombs')
