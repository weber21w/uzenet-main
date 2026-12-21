#!/usr/bin/env python3
from pathlib import Path
R=Path(__file__).resolve().parents[1]
active=['gamedefines.h','logic.h','input.h','bot.h','render.h','adpcm4_audio.c','adpcm_sfx_ids.h']
for fn in active:
    s=(R/fn).read_text().lower()
    assert 'poison' not in s, f'{fn}: poison code/name remains'
assert (R/'data/graphics/powerups.inc').read_text().count('/* tile ') == 20
assert not (R/'data/sfx/poison.wav').exists()
assert 'POISON' not in (R/'data/adpcm4_music.inc').read_text()
print('PASS: poison gameplay, AI, rendering, powerup art, ADPCM SFX and source WAV removed')
