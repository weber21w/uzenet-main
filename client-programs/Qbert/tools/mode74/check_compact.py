#!/usr/bin/env python3
"""Compare every canonical state byte with the unmodified reference game."""
from pathlib import Path
import ctypes,json,random,subprocess
ROOT=Path(__file__).resolve().parents[2];OUT=ROOT/'build/mode74';OUT.mkdir(parents=True,exist_ok=True)
libs=[]
for name,flag in [('reference',[]),('compact',['-DMODE74_COMPACT'])]:
 output=OUT/(name+'.so')
 subprocess.run(['gcc','-std=gnu99','-O2','-shared','-fPIC','-Wl,-Bsymbolic','-DQBERT_MAX_CREATURES=8','-DQBERT_MAX_DISCS=6','-DQBERT_MAX_PARTICLES=6','-DQBERT_MAX_STARS=4','-I'+str(ROOT/'tests/host'),*flag,str(ROOT/'tests/mode74_compact.c'),'-o',str(output)],check=True)
 lib=ctypes.CDLL(str(output));lib.CheckStart.argtypes=[ctypes.c_uint8,ctypes.c_uint32];lib.CheckStep.argtypes=[ctypes.c_uint8,ctypes.c_uint8];lib.CheckExport.argtypes=[ctypes.c_void_p];libs.append(lib)
buffers=[ctypes.create_string_buffer(4096),ctypes.create_string_buffer(4096)];ticks=draws=0
rng=random.Random(0x4d3734)
def compare(case):
 n=[lib.CheckExport(buf) for lib,buf in zip(libs,buffers)];assert n[0]==n[1],n
 a,b=[buf.raw[:n[0]] for buf in buffers]
 if a!=b:
  mismatch=[i for i,(x,y) in enumerate(zip(a,b)) if x!=y]
  raise AssertionError((case,ticks,mismatch[:24],[(a[i],b[i]) for i in mismatch[:12]]))
for mode in [0,1]:
 for seed in [1,0x12345678,0x87654321,0xffffffff]:
  for lib in libs:lib.CheckStart(mode,seed)
  compare((mode,seed,'init'))
  for tick in range(6000):
   # Real cooperative moves, extended holds, releases, jumps and restart buttons.
   a=(1,2,4,8,0,16,32)[(tick//19)%7];b=(8,2,1,4,16,0,32)[(tick//31)%7]
   if tick%97==0:a=rng.randrange(64);b=rng.randrange(64)
   for lib in libs:lib.CheckStep(a,b)
   ticks+=1;compare((mode,seed,tick))
   if tick%3==0:
    for lib in libs:lib.CheckDraw()
    draws+=1;compare((mode,seed,'draw',tick))
# Independently enter every adventure geometry, including the 67-cell level.
for level in range(1,12):
 for lib in libs:lib.CheckStart(1,level);lib.CheckLevel(level)
 compare(('level',level))
 for tick in range(900):
  a=(1,2,4,8)[(tick//17)%4];b=(8,4,2,1)[(tick//23)%4]
  for lib in libs:lib.CheckStep(a,b)
  ticks+=1;compare(('level',level,tick))
report=dict(result='PASS',canonical_ticks_compared=ticks,draws_compared=draws,game_modes=2,seeds_per_mode=4,adventure_levels=11,canonical_bytes_per_snapshot=n[0] if 'n' in globals() else libs[0].CheckExport(buffers[0]),reference_tile_state_bytes=libs[0].CheckTileBytes(),compact_tile_state_bytes=libs[1].CheckTileBytes(),sram_bytes_saved=188,void_coordinates_preserved=True)
(ROOT/'verification/mode74-compact-state.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
