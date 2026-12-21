#!/usr/bin/env python3
from pathlib import Path
from PIL import Image
R=Path(__file__).resolve().parents[1]
img=Image.open(R/'data/graphics/map15/punchfall.png').convert('RGB')
assert img.size==(16,104)
player={(218,0,218),(36,0,0),(145,182,145),(255,109,72),(218,218,218),
        (72,0,145),(255,218,72),(109,72,218),(255,36,0),(218,0,145)}
assert set(img.getdata()) <= player
assert (36,36,72) not in set(img.getdata())
pack=(R/'data/graphics/map15/packed_specialsprites.inc').read_text()
assert pack.count('/* tile ') == 24
logic=(R/'logic.h').read_text(); inp=(R/'input.h').read_text(); ren=(R/'render.h').read_text(); gd=(R/'gamedefines.h').read_text(); spr=(R/'data/graphics/sprites.inc').read_text()
for x in ('Map15TryPunch','Map15FallTick','SPECIAL_SOLID_START','MAP15_FALL_TOTAL_FRAMES'):
    assert x in logic
assert 'BTN_X' in inp and 'Map15TryPunch(i)' in inp
assert '#define FALLING 0b00001000' in gd
assert 'MAP15_FALL_BIG_TILE' in ren and 'Map15PunchRender' in ren
assert '#if MAP == 15' in spr and '#include "map15/packed_specialsprites.inc"' in spr
assert 'mb_pl[p].wait=killer' in logic
print('PASS: CLIFF PUNCH X-punch/fall uses corrected player palette, 24 packed tiles, reused state, and normal kill credit')
