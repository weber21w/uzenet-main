#!/usr/bin/env python3
from pathlib import Path
import re
R=Path(__file__).resolve().parents[1]
b4=(R/'tools/build_adpcm4_music.py').read_text(); b2=(R/'tools/build_adpcm_music.py').read_text()
ids=(R/'adpcm_sfx_ids.h').read_text(); logic=(R/'logic.h').read_text(); boot=(R/'bootfs.c').read_text(); inc=(R/'data/adpcm4_music.inc').read_text()
assert "'title': 'title.flac'" in b2
assert "mt['TITLE']=append_track(menu,[title],-1)" in b4
assert '#define MB_ADPCM4_TITLE_LOOP_FROM 255U' in inc
for n in ('CARTMOVE','CARTSTOP','JUMP'):
    assert 'MB_SFX_'+n in ids
    assert 'MB_ADPCM4_SFX_'+n+'_OFFSET' in inc
assert logic.count('EX_SFX(MB_SFX_CARTMOVE)')>=2
assert logic.count('EX_SFX(MB_SFX_CARTSTOP)')>=2
assert logic.count('EX_SFX(MB_SFX_JUMP)')>=3
assert 'Map8HopTryStart' in logic and 'Map5SeeSawPress' in logic
assert '#define MB_CACHE_LAYOUT_ID     18U' in boot and '#define MB_CACHE_LAYOUT_ID     14U' in boot
assert "{'M','B','4','M','N','U','6','!'}" in boot and "{'M','B','4','G','A','M','6','!'}" in boot
print('PASS: dedicated one-shot title and resident cartmove/cartstop/jump SFX are wired')
