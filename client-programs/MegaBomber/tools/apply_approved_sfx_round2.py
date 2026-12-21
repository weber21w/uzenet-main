#!/usr/bin/env python3
"""Install the approved native auditions, retaining the original title waves."""
from pathlib import Path
import copy,json,re,shutil,subprocess
from capture_midi_soundbank import ROOT,symbols
from finish_midi_audio import write_assets

def main():
 out=ROOT/'build/midi-sfx-round2/assets';out.mkdir(parents=True,exist_ok=True)
 plan=json.loads((ROOT/'build/midi-remaining-sfx-review/plan.json').read_text());fit=json.loads((ROOT/'build/midi-sfx-round2/before/tools/audio_review/fit.json').read_text());original=copy.deepcopy(fit)
 patches={};waves={};effects={}
 for key in ('S08','S15','V02_B','X01'):
  for c in plan['variants'][key]['components']:
   p=str(c['patch']);patches[p]=[c['type'],c['events'],c['end']];waves[p]=23 if key=='V02_B'else c['wave']
 for c in plan['variants']['S09']['components']:
  p=str(c['patch']);ev=[e for e in c['events']if e[1]not in('PC_NOTE_UP','PC_NOTE_DOWN')]
  patches[p]=[c['type'],ev,c['end']];waves[p]=11
 steps={}
 for c in plan['variants']['S09']['components']:
  pending={};points=[]
  for field,cmd,val in c['events']:
   if cmd=='PC_NOTE_UP':pending[field]=val
   elif cmd=='PC_NOTE_DOWN':
    step=pending[field]+(val<<8)
    if not points or points[-1][1]!=step:points.append([field,step])
  steps[str(c['patch'])]=points
 blob=(ROOT/'build/midi-remaining-sfx-review/audition.uze').read_bytes()
 sy=symbols(ROOT/'build/midi-sfx-round2/before/.resident-midi-network-pipeline-map0/resident.elf')
 address=sy['waves']+plan['custom_wave_slot']*256;offset=plan['image_offset']+address
 raw=blob[offset:offset+256];assert len(raw)==256;vowel=[x if x<128 else x-256 for x in raw]
 for name,p in [('plant',8),('cartstop',20),('kick',10)]:
  row=copy.deepcopy(fit['effects'][name]);row.update(noise=False,synth_seconds=patches[str(p)][2]/60,commands=len(patches[str(p)][1])+2);effects[name]=row
 effects['hurryupvoice']={'patch':7,'source_seconds':.6832,'synth_seconds':.7,'commands':len(patches['7'][1])+2,'noise':False,'approved_variant':'B'}
 profile={'approved_date':'2026-12-16','description':'Approved S08/S09/S15/V02 B/X01, with the new landing envelope also used for S07.','patches':patches,'patch_waves':waves,'effects':effects,'hurry_voice_wave':{'slot':23,'samples':vowel},'pause_pitch_steps':steps}
 (ROOT/'data/music/approved_sfx_round2.json').write_text(json.dumps(profile,indent=2)+'\n')
 fit['patches'].update(patches);fit['patch_waves'].update(waves);fit['effects'].update(effects)
 fit['hurry_voice_wave']=profile['hurry_voice_wave'];fit['pause_pitch_steps']=steps
 text=(ROOT/'data/patches.inc').read_text();write_assets(fit,text,out)
 for src,dst in [('patches.inc','data/patches.inc'),('midi_waves.inc','data/midi_waves.inc'),('percussion_patches.inc','data/music/percussion_patches.inc'),('hurry_voice_wave.inc','data/music/hurry_voice_wave.inc'),('pause_pitch_steps.inc','data/music/pause_pitch_steps.inc'),('fit.json','tools/audio_review/fit.json')]:shutil.copy2(out/src,ROOT/dst)
 assert fit['waves']==original['waves']
 assert all(fit['patches'][p]==v for p,v in original['patches'].items()if p not in patches)
 print('Installed approved patches',sorted(patches,key=int),'and one 256-byte hurry vowel; title pages unchanged')
if __name__=='__main__':main()
