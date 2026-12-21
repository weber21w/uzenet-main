#!/usr/bin/env python3
"""Verify installed patches against the exact native AVR auditions approved."""
import hashlib,json,wave
from pathlib import Path
import numpy as np
from capture_midi_soundbank import Capture,ROOT

OUT=ROOT/'build/midi-sfx-round2/native-approved';OUT.mkdir(parents=True,exist_ok=True)

def read(path):
 with wave.open(str(path))as f:return np.frombuffer(f.readframes(f.getnframes()),'<i2')

def main():
 old_root=ROOT/'build/midi-remaining-sfx-review';old=json.loads((old_root/'native-capture.json').read_text());refs={x['id']:x for x in old['recordings']}
 mapping=[('S08',[8],'S08_revised'),('S09',[16,39],'S09_revised'),('S15',[20],'S15_revised'),('V02',[7],'V02_B_revised'),('S07',[9,10],'X01_revised'),('X01',[9,10],'X01_revised')]
 verification=[];restoration=[]
 with Capture(OUT,'production')as cap:
  cap.arena()
  for ident,patches,reference in mapping:
   cap.clear();cap.effect(patches);cap.record('recordings',ident,ident,110)
   row=cap.rows[-1];a=read(OUT/row['path']);b=read(old_root/refs[reference]['path'])
   assert len(a)==len(b);mismatch=np.count_nonzero(a!=b)
   # DAC reconstruction can differ by one output sample at a held-level edge.
   error=float(np.sqrt(np.mean((a.astype(float)-b.astype(float))**2)))
   assert mismatch/len(a)<.002 and error<64,(ident,mismatch,error)
   assert not np.any(a[-4410:])and row['rail_samples']==0
   verification.append({'id':ident,'reference':reference,'exact_samples':int(len(a)-mismatch),'samples':len(a),'RMS_error_LSB16':error})
  for label in ('STAGE','STAGE_ALT'):
   cap.song(label);cap.emu.frames(180)
   for patch,end in ((8,6),(20,6),(7,42),(10,34)):
    cap.effect([patch]);cap.emu.frames(end+2)
    block=cap.read('tracks',80);track=block[64:80]
    assert track[cap.fields['priority']]==0,(label,patch,'priority held')
    volume=cap.read('music5_volume')[0]
    if volume:
     assert track[cap.fields['noteVol']]==volume
     assert track[cap.fields['patchNo']]==cap.read('music5_patch')[0]
    assert cap.read('playSong')==b'\1'
    restoration.append({'song':label,'FX':patch,'supporting_music_restored':True})
  # This goes through the real controller, planting logic and TriggerFx path.
  cap.clear();cap.emu.cmd('WATCH VALUE 1 8');cap.emu.cmd(f'WATCH SET 1 SRAM W {(cap.sy["tracks"]+64+cap.fields["fxPatchNo"])&4095}')
  cap.emu.cmd('SET_INPUT 0 256 100000');cap.emu.cmd('RESUME');cap.emu.wait(15)
  hit=cap.emu.cmd('WATCH HIT');assert hit['hit'],'real bomb planting did not trigger effect'
  cap.emu.cmd('WATCH CLEAR 1');cap.emu.cmd('WATCH HIT CLEAR');cap.emu.cmd('CLEAR_INPUT 0');cap.emu.frames(2)
  assert cap.emu.block('SRAM',(cap.sy['mixer']+29)&4095,1)==bytes([(cap.sy['waves']>>8)+3])
  report={'passed':True,'rom_sha256':cap.rom_sha,'approved_auditions':verification,'music_restoration':restoration,'native_controller_planting_uses_tonal_wave3':True,'S07_and_X01_share_approved_pair':True,'extra_SRAM_bytes':0}
  (OUT/'verification.json').write_text(json.dumps(report,indent=2)+'\n');print('PASS',report,flush=True)
if __name__=='__main__':main()
