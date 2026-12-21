#!/usr/bin/env python3
"""Compare the original death recording, previous patch, and revised patch."""
import json
import numpy as np
from build_midi_audio import read
from midi_audio_review import D,Synth,write,RATE,FRAME

def render(fit,patch):
    typ,events,end=patch
    return Synth(fit['waves'],fit['steps'],
                 {11:(typ,sorted([tuple(e) for e in events],key=lambda e:e[0])+[(end,'PC_NOTE_CUT',0)],end)},fit.get('patch_waves')).effect(11)

def spectral_similarity(reference,pcm):
    scores=[]
    for i in range(0,min(len(reference),len(pcm))-1024,FRAME):
        spectra=[abs(np.fft.rfft(x[i:i+1024]*np.hanning(1024)))[7:340]
                 for x in (reference,pcm)]
        a,b=spectra
        scores.append(float(np.dot(a,b)/(np.linalg.norm(a)*np.linalg.norm(b)+1e-12)))
    return float(np.mean(scores))

fit=json.loads((D/'fit.json').read_text())
previous=json.loads((D/'death-before.json').read_text())
reference=read('deathvoice')
before=render(previous,previous['patch']); after=render(fit,fit['patches']['11'])
write('death-midi-before.wav',before); write('death-midi.wav',after)
segments=[]
for pcm in (reference,before,after):
    segments.extend([pcm/(max(abs(pcm))+1e-12)*.35,np.zeros(RATE//3)])
write('death-comparison.wav',np.concatenate(segments))
report={'spectral_cosine_previous':spectral_similarity(reference,before),
        'spectral_cosine_revised':spectral_similarity(reference,after),
        'order':['original','previous MIDI','revised MIDI'],
        'note':'Software preview; comparison levels normalized. Does not reproduce speech.'}
(D/'death-review.json').write_text(json.dumps(report,indent=2))
print(report)
print(D/'death-comparison.wav')
