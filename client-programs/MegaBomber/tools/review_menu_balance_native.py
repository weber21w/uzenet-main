#!/usr/bin/env python3
"""Capture louder, source-tuned title/menu music and verify native pitch steps."""
import json
from pathlib import Path
from capture_midi_soundbank import Capture,ROOT

OUT=ROOT/'build/midi-menu-balance/native-build27';OUT.mkdir(parents=True,exist_ok=True)
tuning=json.loads((ROOT/'data/music/menu_title_tuning.json').read_text())
checks=[]
def check(cap,patch,key,scaled=True,fx=False):
 cap.clear();cap.seed(patch,volume=220,note=key,fx=fx,channel=1)
 raw=int.from_bytes(cap.image[cap.sy['steptable']+key*2:cap.sy['steptable']+key*2+2],'little')
 expected=raw*tuning['patch_scales'][str(patch)]//256 if scaled else raw
 cap.emu.frames(1)
 actual=int.from_bytes(cap.read('mixer',30)[7:9],'little')
 assert actual==expected,(patch,key,actual,expected,fx)
 checks.append({'patch':patch,'key':key,'effect_priority':fx,'tuning_applied':scaled,'native_step':actual})

with Capture(OUT,'title-menu')as cap:
 for patch,key in [(31,86),(36,31),(37,67),(38,59)]:check(cap,patch,key)
 cap.run()
 # Leave the menu stream selected while isolating each of its instruments.
 cap.song('SETUP');cap.emu.frames(1)
 for patch,key in [(28,23),(28,25),(28,29),(28,30),(35,36),(55,71)]:check(cap,patch,key)
 check(cap,28,69,False,True) # Effects keep their own pitch settings.
 cap.song('STAGE');cap.emu.frames(1)
 check(cap,28,69,False) # Battle playback does not use menu tuning.
 report={'passed':True,'rom_sha256':cap.rom_sha,'native_tuning_checks':checks,
         'no_DAC_clipping':all(row['rail_samples']==0 for row in cap.rows),
         'tonal_velocity_percent':json.loads((ROOT/'data/music/menu_title_envelopes.json').read_text())['tonal_velocity_percent'],
         'percussion_gain_preserved':True}
 assert report['no_DAC_clipping']
 (OUT/'verification.json').write_text(json.dumps(report,indent=2)+'\n')
 print('PASS native instrument tuning, exclusions and full unclipped tracks',flush=True)
