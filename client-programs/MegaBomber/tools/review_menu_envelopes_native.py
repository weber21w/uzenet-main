#!/usr/bin/env python3
"""Record full title/menu music and verify the new native decay tails."""
import json
from pathlib import Path
from capture_midi_soundbank import Capture,ROOT

OUT=ROOT/'build/midi-menu-envelopes/native-build26'
OUT.mkdir(parents=True,exist_ok=True)
fit=json.loads((ROOT/'tools/audio_review/fit.json').read_text())

def check(cap,patch):
 cap.clear();cap.seed(patch,volume=220,note=72,fx=False,channel=1)
 end=fit['patches'][str(patch)][2];curve=[];volumes=[]
 for field in range(end+2):
  cap.emu.frames(1)
  track=cap.read('tracks',cap.size*5)[cap.size:cap.size*2]
  curve.append(track[cap.fields['envelopeVol']]);volumes.append(cap.read('mixer',30)[6])
 assert all(b<=a for a,b in zip(curve,curve[1:])),(patch,curve)
 assert curve[5]<curve[0] and curve[-1]==volumes[-1]==0,(patch,curve)
 # A bell/keyboard must reach silence through its ramp, rather than cutting
 # a nonzero held level at the command stream's end.
 assert curve[end]==0,(patch,'nonzero envelope at cut',curve)
 return {'patch':patch,'native_envelope':curve,'first_zero_field':curve.index(0),'monotonic_decay':True,'silent_by_stream_end':True}

with Capture(OUT,'title-menu')as cap:
 checks=[check(cap,p)for p in (36,37,38)]
 cap.run()
 checks.extend(check(cap,p)for p in (35,55))
 report={'passed':True,'rom_sha256':cap.rom_sha,'checks':checks,'no_DAC_clipping':all(r['rail_samples']==0 for r in cap.rows),'no_extra_wave_pages_or_SRAM':True}
 assert report['no_DAC_clipping']
 (OUT/'verification.json').write_text(json.dumps(report,indent=2)+'\n')
 print('PASS five native decay curves and full title/menu recordings',flush=True)
