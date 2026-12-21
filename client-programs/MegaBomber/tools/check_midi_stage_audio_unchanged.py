#!/usr/bin/env python3
"""Check that title/menu tone work leaves both battle theme pairs unchanged."""
from pathlib import Path
import argparse,json,wave
import numpy as np
from capture_midi_soundbank import Capture,ROOT

parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--output',type=Path,default=ROOT/'build/midi-sfx-round2/stage-audio-regression')
args=parser.parse_args()
out=args.output.resolve();out.mkdir(parents=True,exist_ok=True)
old_root=ROOT/'build/midi-sound-review-build24';old=json.loads((old_root/'manifest.json').read_text());refs={r['label']:r for r in old['recordings']if r.get('label')in('STAGE','STAGE_CRITICAL','STAGE_ALT','STAGE_ALT_CRITICAL')and r['id'].startswith('M')}
checks=[]
with Capture(out,'native')as cap:
 cap.arena()
 for label in ('STAGE','STAGE_CRITICAL','STAGE_ALT','STAGE_ALT_CRITICAL'):
  cap.song(label);cap.record('recordings',label,label,480)
  current=out/cap.rows[-1]['path'];before=old_root/refs[label]['path']
  def read(path):
   with wave.open(str(path))as f:return np.frombuffer(f.readframes(f.getnframes()),'<i2')
  a=read(current);b=read(before)[:len(a)]
  assert np.array_equal(a,b),(label,np.count_nonzero(a!=b),len(a))
  checks.append({'song':label,'native_samples_bit_identical':len(a),'video_fields':480})
 report={'passed':True,'rom_sha256':cap.rom_sha,'checks':checks};(out/'verification.json').write_text(json.dumps(report,indent=2)+'\n');print('PASS',report,flush=True)
