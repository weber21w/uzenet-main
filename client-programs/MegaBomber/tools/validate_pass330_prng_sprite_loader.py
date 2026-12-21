#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
r=Path(__file__).resolve().parents[1]
fd=(r/'functiondefs.h').read_text(); gd=(r/'gamedefines.h').read_text(); rh=(r/'render.h').read_text(); logic=(r/'logic.h').read_text(); im=(r/'intro_main.c').read_text(); mk=(r/'default/Makefile.intro').read_text(); anim=(r/'tools/build_intro_anim.py').read_text()
assert 'u16 prng = 0xA507U;' in gd
assert 'x^=(u16)(x<<7);' in fd and 'x^=(u16)(x>>9);' in fd and 'x^=(u16)(x<<8);' in fd
assert 'SeedPrng(' in fd
assert Image.open(r/'data/graphics/loading.png').size==(128,24)
assert '#define INTRO_BAR_W 12U' in im and '#define INTRO_BAR_Y 0U' in im and '#define LOADER_RENDER_LINES 24U' in im
assert 'x >= (SCREEN_TILES_H*TILE_WIDTH)' in rh and 'y <= 248U' in rh
assert 'if(draw_y < 0)' not in rh
assert 'mb_pl[i].y-ARENA_START_Y' in logic
assert '(*y-ARENA_START_Y)' in logic and 'else if(!(*y & 1))' not in logic
assert 'intro_stunned.png' in mk and '--stunned' in mk
assert "front=fs.crop((16,0,32,24))" in anim
assert "bombdrop" in anim and "stunned" in anim
print('PASS: pass330 stronger deterministic PRNG, top-row sprite clipping, short overlaid loader, revised intro')
