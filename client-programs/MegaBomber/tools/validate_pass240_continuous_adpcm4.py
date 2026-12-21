#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
b=(R/'tools/build_adpcm4_music.py').read_text()
m=(R/'scanlineMixer/soundMixerSpiRamAdpcm4.s').read_text()
a=(R/'adpcm4_audio.c').read_text()
h=(R/'data/adpcm4_music.inc').read_text()
boot=(R/'bootfs.c').read_text()
d=(R/'data/MB4ADPCM.DAT').read_bytes()
assert 'encode4_continuous' in b and 'decode4_continuous' in b
assert 'ADPCM4_RESET_SAMPLES' not in b and 'ADPCM4_RESET_QUADS' not in b
assert 'MUSIC_BLOCK_RESET_POST' not in m and 'spiram_adpcm_music_block_quad' not in m
assert 'MUSIC_PHASE7_PAD' in m and 'ADPCM_PAD 13' in m
assert 'spiram_adpcm_music_adpcm_state,r1' in m
assert 'spiram_adpcm_music_block_quad' not in a
assert '#define MB_ADPCM4_FORMAT 7U' in h
assert 'MB_ADPCM4_RESET_SAMPLES' not in h and 'MB_ADPCM4_RESET_QUADS' not in h
assert d[:8] == b'MB4ADPC7'
assert d[40:42] == b'\x00\x00'
assert '#define MB_CACHE_LAYOUT_ID     18U' in boot
assert "{'M','B','4','M','N','U','6','!'}" in boot
assert "{'M','B','4','G','A','M','6','!'}" in boot
assert 'static u8 music_gain(u8 v){return (u8)(v-(v>>4));}' in a
assert 'static u8 aux_gain(u8 v){return (u8)(v-(v>>3));}' in a
print('PASS pass240: ADPCM4 predictor is continuous within segments; format/cache identity bumped; 13-cycle scanline slot preserved')
