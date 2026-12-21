#!/usr/bin/env python3
"""Render software MIDI previews of the SPC-derived arrangements."""
import json
from midi_audio_review import R,D,Synth,stage,write,synth_for_song
fit=json.loads((D/'fit.json').read_text())
patches={int(k):(v[0],[tuple(e) for e in v[1]]+[(v[2],'PC_NOTE_CUT',0)],v[2]) for k,v in fit['patches'].items()}
names={'TITLE':'bomberman-is-back','STAGE':'bombing-melee','STAGE_CRITICAL':'bombing-melee-critical',
       'STAGE_ALT':'extreme-chaos','STAGE_ALT_CRITICAL':'extreme-chaos-critical',
       'SETUP':'pre-battle','DRAW':'bad-luck','TROPHY':'trophy','MATCHWIN':'winner'}
manifest=json.loads((R/'data/music/sequences/manifest.json').read_text())
for label,name in names.items():
    seconds=min(25,(manifest[label]['duration_frames']+59)//60)
    pcm=stage(synth_for_song(fit,label),seconds,
              (R/'data/music/sequences'/f'{label}.DAT').read_bytes())
    write(f'{name}-spc-midi.wav',pcm)
    print(name,seconds)
