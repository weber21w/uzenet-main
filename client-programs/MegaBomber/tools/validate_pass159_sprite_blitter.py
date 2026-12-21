#!/usr/bin/env python3
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
c=(ROOT/'kernel/videoMode3/videoMode3.c').read_text()
s=(ROOT/'kernel/videoMode3/videoMode3core.s').read_text()
mk=(ROOT/'default/Makefile').read_text()
assert 'PalletBlitSprite' not in c
assert 'BlitSprite4bpp(i,bt' in c
assert '.global BlitSprite4bpp' in s and 'BlitSprite4bpp:' in s
assert 'packed source tile' in s and 'andi r20,0x0f' in s
assert '.global BlitSprite' in s and 'lo8(SpecialSprites)' in s
assert 'BlitSprite(spriteNo,ramTileNo,xy,dxdy);' in c
assert 'sprite_tile_limit=ram_tiles_limit' in c
assert 'if(sprite_tile_limit>RAM_TILES_COUNT)' in c
assert 'if(free_tile_index>sprite_tile_limit)' in c
assert 'RAM_TILES_COUNT := 36' in mk
print('PASS: packed shared sprites and flash direct-color sprites use AVR blitters; 36-tile allocator is clamped')
