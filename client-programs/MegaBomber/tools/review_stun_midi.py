#!/usr/bin/env python3
"""Preview the original hit/stun recording followed by its tonal MIDI patch."""
import json,wave
import numpy as np
from midi_audio_review import R,D,Synth,write,RATE
fit=json.loads((D/'fit.json').read_text())
patches={int(k):(v[0],[tuple(e) for e in v[1]]+[(v[2],'PC_NOTE_CUT',0)],v[2])
         for k,v in fit['patches'].items()}
pcm=Synth(fit['waves'],fit['steps'],patches,fit.get('patch_waves')).effect(40)
write('stun-midi.wav',pcm)
with wave.open(str(R/'tools/audio_reference/stuckvoice.wav')) as f:
    assert f.getframerate()==RATE
    reference=np.frombuffer(f.readframes(f.getnframes()),dtype='<i2')/32768
write('stun-comparison.wav',np.concatenate([
    reference/max(abs(reference))*.35,np.zeros(RATE//3),
    pcm/max(abs(pcm))*.35]))
print('Original hit/stun recording, then MIDI:',D/'stun-comparison.wav')
