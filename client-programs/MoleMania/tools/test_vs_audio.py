#!/usr/bin/env python3
"""Validate the original-derived VS stream and actual C event dispatcher."""
import argparse,json,re,subprocess,os,sys,shutil
from pathlib import Path
from verify_audio import verify_midi
R=Path(__file__).resolve().parents[1];D=R/'build/vs-audio-tests';D.mkdir(parents=True,exist_ok=True)
p=argparse.ArgumentParser();p.add_argument('--cc');a=p.parse_args()
subprocess.run([sys.executable,str(R/'tools/build_vs_audio.py'),'--check'],check=True)
verify_midi(R/'audio/midi/vs.mid', (0,1,2))
text=(R/'data/vs_audio.inc').read_text();body=text.split('mm_song_vs[] PROGMEM = {')[1].split('}')[0];data=bytes(map(int,body.split(',')))
# Decode the actual kernel byte format independently and run through two
# loop boundaries. This catches missing note-offs and zero-delay loop hangs.
pos=0;loop=0;tick=0;loops=0;notes=set();rest=set();programs={};steps=0
while tick<5000:
 b=data[pos];pos+=1;steps+=1;assert steps<50000
 if b>>5<5:
  c=b>>5;arg=data[pos];pos+=1;vol=(b&31)|((arg&128)>>2)
  (notes if vol else rest).add(c);assert (arg&127)<=127
 elif b>>5==5:
  programs[b&7]=data[pos];pos+=1;assert programs[b&7]<18
 elif b>>5==6:
  tag=b&3
  if tag==0:assert loop;pos=loop;loops+=1
  elif tag==1:loop=pos
  elif tag==2:raise AssertionError('VS theme unexpectedly stops')
  else:
   delay=((b&28)>>2)+1
   if delay==8:delay=data[pos];pos+=1
   assert delay;tick+=delay
 else:raise AssertionError('unexpected stream controller')
assert loops>=2 and notes=={0,1,2} and notes<=rest and set(programs)==notes
(D/'avr').mkdir(exist_ok=True)
(D/'avr/pgmspace.h').write_text('#define PROGMEM\n')
commands=sorted(set(re.findall(r'\b(?:PC_\w+|PATCH_END)\b',(R/'data/mole_audio_patches.inc').read_text())))
header='#pragma once\n#include <stdint.h>\n#include <stdbool.h>\n#define PROGMEM\ntypedef struct {uint8_t type,a;const char *cmd;uint8_t b,c;} Patch;\nvoid InitMusicPlayer(const Patch *p);void TriggerFx(uint8_t,uint8_t,bool);\n'
header+='\n'.join('#define '+n+' '+str(i) for i,n in enumerate(commands))+'\n'
(D/'uzebox.h').write_text(header)
(D/'test.c').write_text('#include <assert.h>\n#include <stdio.h>\n#include "uzebox.h"\n#include "vs_audio.h"\nstatic unsigned calls,patch;static const Patch *table;\nvoid InitMusicPlayer(const Patch *p){table=p;}\nvoid TriggerFx(uint8_t p,uint8_t vol,bool force){assert(vol==255 && force);patch=p;calls++;}\nint main(void){\n MoleVs v={0};MoleVsAudioInit();assert(table && MoleVsAudioSong());\n for(unsigned i=0;i<21;i++)assert(table[i].cmd);\n MoleVsAudioStep(&v);assert(!calls);\n v.events=VS_EV_HOE_SWING;MoleVsAudioStep(&v);assert(calls==1 && patch==18);\n v.events=VS_EV_HOE_THROW;MoleVsAudioStep(&v);assert(calls==2 && patch==19);\n v.events=VS_EV_HOE_LAND;MoleVsAudioStep(&v);assert(calls==3 && patch==20);\n v.events=VS_EV_HOE_SWING|VS_EV_HURT;MoleVsAudioStep(&v);assert(calls==4 && patch==17);\n v.events=0;MoleVsAudioStep(&v);assert(calls==4);\n puts("PASS committed VS audio dispatch, patch table and event priorities");\n}\n')
exe=D/('test.exe' if os.name=='nt' else 'test')
cmd=[a.cc or shutil.which('gcc') or 'C:/mingw32/bin/gcc.exe','-std=c99','-O2','-I'+str(D),'-I'+str(R),str(D/'test.c'),str(R/'vs_audio.c'),'-o',str(exe)]
subprocess.run(cmd,check=True);subprocess.run([str(exe)],check=True)
print('PASS VS theme:',len(data),'bytes,',loops,'verified loop boundaries, all melodic channels and rests')
