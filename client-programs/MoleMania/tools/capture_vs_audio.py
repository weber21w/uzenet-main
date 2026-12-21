#!/usr/bin/env python3
"""Capture VS music and differential hoe audio from a user-supplied linked ROM.

Requires the private states produced during reference capture: the role intro
in build/vs-tgb/vs3.state and gameplay in build/vs-reference/stage01.state.
Only observations are written; cartridge bytes and save states stay private.
"""
import argparse,json
from pathlib import Path
from tgb_reference import LinkedReference,observation

def capture(gb, frames, seat=0, key=0, music=False):
 samples=[];writes=[];keys=[];before=None
 for frame in range(frames):
  gb.run(1,8 if music and frame<5 else 0,8 if music and frame<5 else key if frame<3 else 0)
  s,m,a=observation(gb.state(),seat);samples.append(s)
  keys.append([a.sq1_init_freq,a.sq1_init_vol,a.sq1_type,a.sq2_init_freq,a.sq2_init_vol,a.sq2_type,a.wav_freq,m[12],m[18],a.noi_init_vol])
  if before:
   for name,address in [('pulse1',0xff14),('pulse2',0xff19),('wave',0xff1e),('noise',0xff23)]:
    volume='volumeCode' if name=='wave' else 'volume'
    if s[name]['active'] and s[name][volume]>before[name][volume]:
     writes.append(dict(frame=frame,address=address,value=128))
  before=s
 result=dict(samples=samples,writes=writes,frameCount=frames)
 if music:result.update(name='vs',frameRate=60,keys=keys,writes=[])
 return result

def main():
 p=argparse.ArgumentParser(description=__doc__)
 p.add_argument('--core',default='build/research/tgbdual/tgbdual_libretro.dll')
 p.add_argument('--rom',default='build/research/mole_mania_dx.gbc')
 p.add_argument('--intro-state',type=Path,default=Path('build/vs-tgb/vs3.state'))
 p.add_argument('--stage-state',type=Path,default=Path('build/vs-reference/stage01.state'))
 p.add_argument('--out',type=Path,default=Path('build/vs-audio'))
 a=p.parse_args();a.out.mkdir(parents=True,exist_ok=True)
 with LinkedReference(a.core,a.rom) as gb:
  gb.restore(a.intro_state)
  (a.out/'music-onset.json').write_text(json.dumps(capture(gb,2800,music=True)))
  for name,key in [('hoe_swing',256),('hoe_throw',1)]:
   traces={}
   for action in [False,True]:
    gb.restore(a.stage_state)
    traces['action' if action else 'baseline']=capture(gb,240,seat=1,key=key if action else 0)
   (a.out/(name+'.json')).write_text(json.dumps(dict(name=name,kind='effect-differential',**traces)))
 print('Captured VS music and two differential hoe traces; run tools/build_vs_audio.py --captures',a.out)

if __name__=='__main__':main()
