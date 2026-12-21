#!/usr/bin/env python3
from pathlib import Path
import re
R=Path(__file__).resolve().parents[1]
ac=(R/'adpcm_audio.c').read_text(); logic=(R/'logic.h').read_text(); gui=(R/'gui.h').read_text(); inc=(R/'data/adpcm_music.inc').read_text(); asm=(R/'scanlineMixer/soundMixerSpiRamAdpcm.s').read_text()
assert {p.name for p in (R/'data/voice').glob('*.wav')}=={'stuckvoice.wav','hurryupvoice.wav','drawgamevoice.wav','deathvoice.wav','throwvoice.wav'}
assert '#define MB_ADPCM_VOICE_COUNT 5U' in inc
for k in ['STUCK','HURRYUP','DRAWGAME','DEATH','THROW']:
    for x in ['OFFSET','LENGTH','SAMPLES','FIRST0','FIRST1']: assert f'MB_ADPCM_VOICE_{k}_{x}' in inc
assert 'volatile u8 spiram_adpcm_sfx_fifo[2];' in ac and 'static Voice speech;' not in ac and 'mix_stream' not in ac
assert '.extern spiram_adpcm_sfx_fifo' in asm and '.extern spiram_adpcm_state' not in asm
for t in ['MB_VOICE_STUCK','MB_VOICE_HURRYUP','MB_VOICE_DEATH','MB_VOICE_THROW']: assert t in logic,t
assert 'MB_VOICE_DRAWGAME' in gui
assert re.search(r'roundtime == \(60\*SEC\).*?MB_VOICE_HURRYUP',logic,re.S)
assert 'MB_SFX_TELEPORT' in logic
assert 'MB_SFX_TELEPORT2' not in (R/'adpcm_sfx_ids.h').read_text()
print('PASS: five named voices share the single scanline auxiliary ADPCM voice with SFX')
print('PASS: stun, 1:00, draw, death and throw trigger sites remain wired; live teleport clip remains SFX; orphan TELEPORT2 is non-resident')
