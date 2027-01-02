#!/usr/bin/env python3
"""Measure actual Mode 74 background and sprite tile requirements."""
from pathlib import Path
from collections import Counter
import json,mmap,itertools
ROOT=Path(__file__).resolve().parents[2];work=ROOT/'build/mode74'
counts=Counter();fulls=[];boards=[];sprite_cells=[];palette_counts=[]
for name,out in [('boards',boards),('frames',fulls)]:
 with (work/(name+'.bin')).open('rb') as f,mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ) as m:
  for at in range(0,len(m),8192):
   data=m[at:at+8192]
   tiles=[b''.join(data[(y+r)*64+x:(y+r)*64+x+4] for r in range(8)) for y in range(0,128,8) for x in range(0,64,4)]
   out.append(tiles)
   if name=='boards':counts.update(tiles)
   else:palette_counts.append(len(set(c for b in data for c in (b>>4,b&15))))
for b,f in zip(boards,fulls):sprite_cells.append(sum(a!=z for a,z in zip(b,f)))
solids=[bytes([c*17])*32 for c in range(16)]
ordered=solids+[t for t,n in counts.most_common() if t not in solids]
def stats(v):return dict(maximum=max(v),p95=sorted(v)[int(len(v)*.95)],median=sorted(v)[len(v)//2])
result=dict(method='Compare board-only and full-reference images. Non-board changes include actors, HUD, particles, flashes and wipes. Dictionaries use frequent board patterns and optimistically permit global ROM access.',frames=len(fulls),background_unique_patterns=len(counts),non_board_modified_cells=stats(sprite_cells),maximum_colours_in_frame=max(palette_counts),configurations=[])
for n in [192,384,512,768,1024]:
 known=set(ordered[:n]);needed=[len(set(f)-known) for f in fulls]
 board_missing=[len(set(b)-known) for b in boards]
 result['configurations'].append(dict(rom_tiles=n,rom_pixel_bytes=n*32,ideal_frame_ram_tiles=stats(needed),background_only_ram_tiles=stats(board_missing),frames_fitting_40=sum(c<=40 for c in needed)))
(ROOT/'verification/mode74-capacity-study.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
