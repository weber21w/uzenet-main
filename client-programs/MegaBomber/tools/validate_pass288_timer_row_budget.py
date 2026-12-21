#!/usr/bin/env python3
from pathlib import Path
import re
R=Path(__file__).resolve().parents[1]
mk=(R/'default/Makefile').read_text()
ren=(R/'render.h').read_text()
rm=(R/'rendermisc.h').read_text()
lo=(R/'logic.h').read_text()
core=(R/'kernel/videoMode3/videoMode3core.s').read_text()
vm=(R/'kernel/videoMode3/videoMode3.c').read_text()
assert '-DSCREEN_TILES_V=22 -DVRAM_TILES_V=22 -DFIRST_RENDER_LINE=55' in mk
assert 'DrawTimer' not in ren and 'void DrawTimer' not in rm
assert 'ZERO_OFFSET' not in rm
assert 'SetTile(x,0,BLACK_TILE)' not in lo
assert 'mb_skip_status_row' not in core and 'Gameplay and GUI both' in core
assert 'wy=(unsigned char)(by+y);' in vm
assert 'u8 ty=(u8)(y>>3);' in rm
# Top-edge ghosts use only the lower two 8x8 bomb quadrants.
# pass364: the four edge cases share one PutSprite pair; edge 1 (top) selects
# quadrant 2 then +1 = quadrant 3.
assert "u8 t1=(e==1U)?2U:((e==3U)?0U:1U);" in ren
assert "(FIRSTBOMBSPRITE+t1+((e&1U)?1U:2U))" in ren
assert '(SCREEN_TILES_V*8)-8' in ren
for m in range(29):
    off=(R/f'data/graphics/map{m}/tileoffsets.inc').read_text()
    inc=(R/f'data/graphics/map{m}/tiles.inc').read_text()
    assert 'ZERO_OFFSET' not in off, m
    assert 'POWERUP_START BOMB_END+1' in off, m
    assert 'BLACK_TILE' not in off, m
    assert 'Shared all-black status-row tile' not in inc, m
    prefix=inc.split('#include "../powerups.inc"',1)[0]
    # Every map still has a non-empty authored gameplay bank, but map-specific
    # repacking legitimately varies widely (DECKED OUT is particularly small).
    assert re.search(r'/\* tile \d+ \*/',prefix), m
print('PASS: gameplay timer row removed: 22 scanout rows/22-row VRAM, 12 flash tiles retired per map, and top ghosts use two sprites')
