#!/usr/bin/env python3
"""Restore source attack color in the dedicated title and setup wave pages."""
import json,shutil
from pathlib import Path
import numpy as np
from capture_midi_soundbank import ROOT
from spc_samples import decode,fit as fit_source_loop
from finish_midi_audio import write_assets

out=ROOT/'build/midi-menu-tones';out.mkdir(exist_ok=True)
fit=json.loads((ROOT/'tools/audio_review/fit.json').read_text())
profile={'description':'Dedicated title bass/chord and setup wave pages blended with their source BRR attack cycles.','waves':{},'sources':{}}
for slot,song,src,period,amount in [(21,'04 Pre-Battle Preparations',9,288,.55),(22,'03 Bomberman is Back!',2,240,.50),(24,'03 Bomberman is Back!',4,32,.40)]:
 source=(ROOT/'data/music/spc'/f'{song}.spc').read_bytes();a,length,_=decode(source,src)
 # Always start from the source loop, so rerunning this tool never blends
 # another layer of attack color into an already polished waveform.
 original=fit_source_loop(source,src,period)['wave']
 attack=a[:len(a)-length];base=np.array(original,float);base-=base.mean();base/=max(abs(base))
 cycles=[]
 for i in range(min(12,int(len(attack)/period)-1)):
  cycle=np.interp(np.arange(256)*period/256+i*period,np.arange(len(attack)),attack);cycle-=cycle.mean()
  if max(abs(cycle))<1:continue
  cycle/=max(abs(cycle));shift=max(range(256),key=lambda k:np.dot(np.roll(cycle,k),base));cycles.append(np.roll(cycle,shift))
 assert cycles
 attack=np.mean(cycles,axis=0);attack-=attack.mean();attack/=max(abs(attack))
 mixed=base*(1-amount)+attack*amount;mixed-=mixed.mean();mixed=np.rint(mixed/max(abs(mixed))*max(abs(np.array(original)))).astype(int)
 fit['waves'][slot]=mixed.tolist();profile['waves'][str(slot)]=mixed.tolist();profile['sources'][str(slot)]={'song':song,'source_sample':src,'period':period,'attack_fraction':amount}
(ROOT/'data/music/menu_title_tones.json').write_text(json.dumps(profile,indent=2)+'\n')
stage=out/'assets';stage.mkdir(exist_ok=True);write_assets(fit,(ROOT/'data/patches.inc').read_text(),stage)
for src,dst in [('patches.inc','data/patches.inc'),('midi_waves.inc','data/midi_waves.inc'),('fit.json','tools/audio_review/fit.json'),('percussion_patches.inc','data/music/percussion_patches.inc'),('hurry_voice_wave.inc','data/music/hurry_voice_wave.inc'),('pause_pitch_steps.inc','data/music/pause_pitch_steps.inc')]:shutil.copy2(stage/src,ROOT/dst)
print('Updated dedicated source attack/sustain waves:',list(profile['waves']))
