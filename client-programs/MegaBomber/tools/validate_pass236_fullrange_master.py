#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
g=(R/'gamedefines.h').read_text(); a=(R/'adpcm4_audio.c').read_text(); l=(R/'logic.h').read_text()
assert '#ifdef MEGABOMBER_ADPCM4' in g and '#define NORMAL_VOL 255' in g
assert '#define ROUND_AUDIO_FADE_STEP 8U' in g
assert '#define NORMAL_VOL 128' in g and '#define ROUND_AUDIO_FADE_STEP 4U' in g
assert 'static u8 music_gain(u8 v){return (u8)(v-(v>>4));}' in a
assert 'static u8 aux_gain(u8 v){return (u8)(v-(v>>3));}' in a
assert 'masterVolume > ROUND_AUDIO_FADE_STEP' in l
print('PASS pass236: ADPCM4 master uses 0..255 with near-unity safe channel gains and preserved round-fade duration')
