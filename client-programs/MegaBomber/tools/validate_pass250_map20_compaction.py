#!/usr/bin/env python3
from pathlib import Path
r=Path(__file__).resolve().parents[1]
lo=(r/'logic.h').read_text(); vm=(r/'kernel/videoMode3/videoMode3.c').read_text(); core=(r/'kernel/videoMode3/videoMode3core.s').read_text()
off=(r/'data/graphics/map20/tileoffsets.inc').read_text(); assert '#define BLOCK_END BLOCK_START+23' in off and 'NUM_SPECIAL_TILES 40' in off
assert 'MYSTERY_NOINLINE' in lo and 'MysteryRidePixel' in lo and 'MbU8Diff(px,qx)<16' in lo
assert 'Map20UnderSubTile' not in lo
assert 'MYSTERY_CART_PALLET' in lo and 'MYSTERY_DEBRIS_PALLET' in lo
assert 'MysteryDrawPortals' in lo and 'MysteryPortalLoadFrame' not in lo
assert not (r/'data/graphics/map20/portal_anim.inc').exists()
assert (r/'data/graphics/map20/packed_specialsprites.inc').read_text().count('/* packed tile ')==12
assert '#if MAP == 4 || MAP == 7\n.global BlitSprite' in core
assert '#elif MAP == 4 || MAP == 7' in vm
for m in range(22): assert (r/'data/graphics'/f'map{m}'/'leveltiles.png').exists(),m
print('PASS: MAP20 compact route/restore/packed sprites, flash warp frames, and MAP0..21 canonical leveltiles.png coverage are consistent')
