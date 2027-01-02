#!/usr/bin/env python3
"""Optimistic, Mode-74-aware dictionary bounds, not an allocator benchmark."""
from pathlib import Path
import json
import numpy as np
ROOT=Path(__file__).resolve().parents[2];work=ROOT/'build/mode74'
data=np.fromfile(work/'frames.bin',dtype=np.uint8).reshape(-1,128,64)
metadata=np.fromfile(work/'metadata.bin',dtype=np.uint8).reshape(-1,5)
reports=[]
for normalized,aligned in [(False,False),(True,False),(True,True)]:
 pix=data.copy()
 if normalized:
  for i,m in enumerate(metadata):
   mapping={0:0,5:5,6:6,7:7};available=[c for c in range(16) if c not in mapping]
   for c in [*m[:3],*range(16)]:
    if c not in mapping:mapping[c]=available.pop(0)
   table=np.array([(mapping[b>>4]<<4)|mapping[b&15] for b in range(256)],dtype=np.uint8)
   pix[i]=table[pix[i]]
 if aligned:
  colors=np.empty((len(pix),136,136),dtype=np.uint8);colors.fill(0)
  for i,m in enumerate(metadata):
   row=np.empty((128,128),dtype=np.uint8);row[:,::2]=pix[i]>>4;row[:,1::2]=pix[i]&15
   fx,fy=map(int,m[3:]);colors[i,fy:fy+128,fx:fx+128]=row
  pix=(colors[:,:,::2]<<4)|colors[:,:,1::2]
 height,width=pix.shape[1:];n=height//8
 tiles=pix.reshape(-1,n,8,n,4).transpose(0,1,3,2,4).copy().reshape(-1,32).view('V32').reshape(-1,n*n)
 patterns,inverse,counts=np.unique(tiles,return_inverse=True,return_counts=True)
 order=np.argsort(counts)[::-1]
 indices=inverse.reshape(tiles.shape)
 item=dict(normalized_palette=normalized,camera_aligned=aligned,unique_patterns=len(patterns),configurations=[])
 for budget in [192,384,512,768,1024]:
  known=np.zeros(len(patterns),dtype=bool);known[order[:budget]]=True
  misses=[len(np.unique(row[~known[row]])) for row in indices]
  item['configurations'].append(dict(rom_tiles=budget,rom_pixel_bytes=budget*32,maximum_unique_writable_patterns=max(misses),p95_unique_writable_patterns=int(np.percentile(misses,95)),frames_over_32=int(sum(x>32 for x in misses)),frames_over_64=int(sum(x>64 for x in misses))))
 reports.append(item)
result=dict(frames=len(data),method='Frequency dictionary trained on every full reference frame, with unrestricted global access to all ROM patterns. This is an optimistic bound; stock Mode 74 selects only 3x64 ROM patterns per tile row and its sprite allocator does not deduplicate RAM tiles.',cases=reports)
(ROOT/'verification/mode74-dictionary-study.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
