#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
logic=(root/'logic.h').read_text()
start=logic.index('void RoundFade()')
end=logic.index('u8 CalculateVictor()',start)
rf=logic[start:end]
assert '#ifdef MEGABOMBER_ADPCM' in rf
assert 'if(MbAdpcmSfxBusy())' in rf and 'return;' in rf
assert 'FadeOut(2,false);' in rf
assert 'masterVolume > ROUND_AUDIO_FADE_STEP' in rf and 'masterVolume-ROUND_AUDIO_FADE_STEP' in rf
assert rf.index('if(MbAdpcmSfxBusy())') < rf.index('FadeOut(2,false);')
assert rf.index('FadeOut(2,false);') < rf.index('SetMasterVolume(')
# Result transition must still wait for the kernel video fade to reach black.
logic_main=logic[logic.index('void Logic()'):]
assert 'RoundFade();' in logic_main
assert 'if(fadeStep == 0)' in logic_main
assert logic_main.index('RoundFade();') < logic_main.index('if(fadeStep == 0)')
print('PASS pass218: ROUND WIN waits for SFX completion, then audio/video fade before results')
