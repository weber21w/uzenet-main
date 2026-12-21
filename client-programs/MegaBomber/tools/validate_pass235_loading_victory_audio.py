#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
b=(R/'bootfs.c').read_text(); g=(R/'gui.h').read_text(); a=(R/'adpcm4_audio.c').read_text(); m=(R/'default/Makefile').read_text(); v=(R/'kernel/videoMode3/videoMode3.c').read_text()
assert 'BootFsProgress' not in b and 'LOADING' not in b
assert 'SetRenderingParameters(FIRST_RENDER_LINE,0);' in b
assert 'SetRenderingParameters(FIRST_RENDER_LINE,FRAME_LINES);' in b
vict=g[g.index('void VictoryMenu()'):g.index('void PreGameMenu()')]
assert 'RestoreBackground();' in vict
assert 'ram_tiles_reserved=0;' in vict and 'ram_tiles_limit=0;' in vict
assert 'ram_tiles_reserved=RAM_TILES_COUNT;' not in vict
assert 'Logical VRAM was never modified here' in v
assert 'static u8 music_gain(u8 v){return (u8)(v-(v>>4));}' in a
assert 'static u8 aux_gain(u8 v){return (u8)(v-(v>>3));}' in a
assert 'volume>192u' not in a and 'mv>>=1' not in a and 'aux_is_explosion' not in a
assert 'analyze-adpcm4-levels:' in m and 'analyze_adpcm4_levels.py' in m
print('PASS current: MAP0 black fast-load, result-screen restore ownership, and ADPCM4 headroom policy')
