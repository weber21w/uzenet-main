#!/usr/bin/env python3
from pathlib import Path
import json,re
R=Path(__file__).resolve().parents[1]
G=R/'data'/'graphics'
M=json.loads((G/'graphics_manifest.json').read_text())

# Only these maps use generated keyed ForegroundMask banks. MAP3 has its own
# separate TreeForegroundMask pipeline and is intentionally not in this set.
fg_users={2,9}
for m in range(16):
    cfg=M['maps'][str(m)]
    want=(m in fg_users)
    assert bool(cfg['foreground_masks'])==want,(m,'foreground manifest',cfg['foreground_masks'])
    txt=(G/f'map{m}'/'foreground.inc').read_text()
    assert ('ForegroundMask[]' in txt)==want,(m,'foreground generated data')
mi=(G/'mapincludes.inc').read_text()
assert mi.count('foreground.inc')==3
assert '#include "map2/foreground.inc"' in mi and '#include "map9/foreground.inc"' in mi and '#include "map27/foreground.inc"' in mi

# Manifest-driven direct-color flash sprite banks are needed only by MAP4 and
# MAP7. MAP20 retains its 12 special tiles as packed 4bpp GameSprites entries.
ss_users={4,7}
for m in range(16):
    cfg=M['maps'][str(m)]
    want=(m in ss_users)
    assert bool(cfg['special_sprites'])==want,(m,'special sprite manifest',cfg['special_sprites'])
    txt=(G/f'map{m}'/'specialsprites.inc').read_text()
    count=txt.count('/* tile ')
    assert bool(count)==want,(m,'special sprite generated data',count)
assert (G/'map20'/'specialsprites.inc').read_text().count('/* tile ')==0
assert (G/'map20'/'packed_specialsprites.inc').read_text().count('/* packed tile ')==12
for m in (16,17,18,19,21):
    assert (G/f'map{m}'/'specialsprites.inc').read_text().count('/* tile ')==0
for m in (16,17,18,19,20,21):
    assert 'ForegroundMask[]' not in (G/f'map{m}'/'foreground.inc').read_text()

spr=(G/'sprites.inc').read_text()
for m in (4,7): assert f'map{m}/specialsprites.inc' in spr
assert 'map20/packed_specialsprites.inc' in spr
assert 'map20/specialsprites.inc' not in spr
for m in (0,1,2,3,5,6,8,9,10,11,12,13,14,15,16,17,18,19,21):
    assert f'map{m}/specialsprites.inc' not in spr
frames=(G/'frames.inc').read_text()
assert 'map4/specialframes.inc' in frames and 'map20/specialframes.inc' in frames
for m in (1,2,3): assert f'map{m}/specialframes.inc' not in frames

# Revised MAP4: 5 softblock frames, 2 wall frames, unchanged 28 special tiles.
o=(G/'map4'/'tileoffsets.inc').read_text()
assert '#define BLOCK_END BLOCK_START+19' in o
assert '#define WALL_END WALL_START+7' in o
assert M['maps']['4']['base_tiles']==139
assert (G/'map4'/'specialtiles.inc').read_text().count('/* tile ')==28
logic=(R/'logic.h').read_text()
assert 'Only two authored hardblock frames remain' in logic
assert 'RAM_TILES_COUNT+WALL_START+4' in logic and 'vram[o]=(u8)(vram[o]+d);' in logic

mk=(R/'default'/'Makefile').read_text()
for m in (0,1,3,5,6,8,10,11,12,13,14,15):
    assert f'map{m}/foreground.png' not in mk,(m,'dead foreground dependency')
for m in (0,1,2,3,5,6,8,9,10,11,12,13,14,15):
    assert f'map{m}/specialsprites.png' not in mk,(m,'dead special-sprite dependency')
for token in ('map2/foreground.png','map9/foreground.png','map4/specialsprites.png','map7/specialsprites.png'):
    assert token in mk,token

print('PASS: only real foreground/special-sprite users compile asset banks; MAP4 uses 5 block + 2 wall frames')
