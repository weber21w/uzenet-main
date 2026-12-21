#!/usr/bin/env python3
"""Software listening preview of the two-voice pause patch."""
import json,wave
import numpy as np
from midi_audio_review import R,D,Synth,write,RATE
fit=json.loads((D/'fit.json').read_text())
patches={int(k):(v[0],[tuple(e) for e in v[1]]+[(v[2],'PC_NOTE_CUT',0)],v[2]) for k,v in fit['patches'].items()}
synth=Synth(fit['waves'],fit['steps'],patches,fit.get('patch_waves'))
synth.start(4,16); synth.start(1,39)
pcm=np.concatenate([synth.render_frame() for _ in range(74)])
write('pause-spc-midi.wav',pcm)
with wave.open(str(R/'data/sfx/pause.wav')) as f:
    assert f.getframerate()==RATE
    reference=np.frombuffer(f.readframes(f.getnframes()),dtype='<i2')/32768
# Normalize only the comparison so timbre/timing can be assessed at equal level.
write('pause-spc-comparison.wav',np.concatenate([
    reference/max(abs(reference))*.35,np.zeros(RATE//3),
    pcm/max(abs(pcm))*.35]))
print('Original SPC pause, then the MIDI adaptation:',D/'pause-spc-comparison.wav')
