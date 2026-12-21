#!/usr/bin/env python3
from pathlib import Path
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
GFX = ROOT / 'data' / 'graphics'

# Every arena has one canonical source strip.
for i in range(22):
    p = GFX / f'map{i}' / 'leveltiles.png'
    assert p.is_file(), f'missing canonical source: {p.relative_to(ROOT)}'

# Legacy alternate source names are gone for the maps converted in pass 253.
legacy = {
    16: 'magnetron_specials.png',
    17: 'nonstop_objects.png',
    18: 'swirly_candy_objects.png',
    19: 'move_n_grove_objects.png',
    20: 'mystery_cart_objects.png',
    21: 'decked_out_strip.png',
}
for i, name in legacy.items():
    assert not (GFX / f'map{i}' / name).exists(), f'legacy source still present: map{i}/{name}'

# The user-authored cut-down MAP20 strip has three 16x16 warp frames.
map20 = GFX / 'map20'
with Image.open(map20 / 'leveltiles.png') as im:
    assert im.size == (16, 704), f'unexpected MAP20 source size {im.size}; expected 16x704'

# MAP20 warp art is ordinary flash MapTiles: 3 frames * four 8x8 tiles.
off = (map20 / 'tileoffsets.inc').read_text()
assert '#define NUM_SPECIAL_TILES 40' in off
assert '#define MYSTERY_PORTAL0 (SPECIAL_START+0)' in off
assert '#define MYSTERY_PORTAL1 (MYSTERY_PORTAL0+4)' in off
assert '#define MYSTERY_PORTAL2 (MYSTERY_PORTAL1+4)' in off
assert '#define MYSTERY_TRACK_V  (SPECIAL_START+12)' in off
assert 'MYSTERY_PORTAL_RAM_BASE' not in off
assert not (map20 / 'portal_anim.inc').exists()

logic = (ROOT / 'logic.h').read_text()
assert 'static void MysteryDrawPortals(u8 frame)' in logic
assert 'u8 base=(u8)(MYSTERY_PORTAL0+(frame<<2));' in logic
assert 'ram_tiles_limit=RAM_TILES_COUNT;' in logic
assert 'if(++mystery_cart.portal_frame>=3) mystery_cart.portal_frame=0;' in logic
assert 'MYSTERY_PORTAL_RAM_BASE' not in logic

video = (ROOT / 'kernel' / 'videoMode3' / 'videoMode3.c').read_text()
assert 'LEVEL_PORTAL_RAM_BASE' not in video
assert '#if MAP == 5 || (MAP == 20 && MYSTERY_CART_GIMMICK)' in video
assert '((unsigned int)(MYSTERY_PORTAL0+portalTile))*(8*TILE_WIDTH)' in video
assert '#define PORTAL_SOURCE_BYTE(p) pgm_read_byte(p)' in video
# MAP5 has since joined MAP20 in using flash-backed portal art.
assert 'MAP4_PORTAL0+portalTile' in video
assert 'immutable RAM slots' not in video

makefile = (ROOT / 'default' / 'Makefile').read_text()
for i in range(22):
    assert f'../data/graphics/map{i}/leveltiles.png' in makefile, f'Makefile missing map{i}/leveltiles.png dependency'

print('PASS: pass253 gives map0..map21 canonical leveltiles.png sources and MAP20 uses 3 flash warp frames with no reserved portal ram_tiles')
