#!/usr/bin/env python3
"""Balance a lossless tile dictionary for worst-case writable cell pressure."""
from pathlib import Path
import json
import numpy as np
ROOT=Path(__file__).resolve().parents[2];work=ROOT/'build/mode74'
data=np.load(work/'semantic-tiles.npz');bg=data['background'].view('V32').reshape(-1,289);full=data['complete'].view('V32').reshape(-1,289);mask=data['visible']
patterns,inv=np.unique(np.concatenate([bg[mask],full[mask]]),return_inverse=True)
count=np.count_nonzero(mask);frames=np.broadcast_to(np.arange(len(bg))[:,None],bg.shape)[mask]
complete=np.zeros((len(bg),len(patterns)),dtype=np.uint16)
np.add.at(complete,(frames,inv[count:]),1)
indices=np.full(full.shape,-1,dtype=np.int32);indices[mask]=inv[count:]
remaining=np.sum(complete,axis=1,dtype=np.int32);chosen=np.zeros(len(patterns),dtype=bool);order=[];global_weight=np.sum(complete,axis=0,dtype=np.int64)
reports=[]
for size in range(1,1025):
 worst=int(np.argmax(remaining));candidates=np.unique(indices[worst]);candidates=candidates[(candidates>=0)&~chosen[candidates]]
 assert len(candidates)
 # The worst frame decides priority. Frequency only breaks ties, ensuring
 # uncommon levels and palette aliases are not sacrificed to the average.
 scores=complete[worst,candidates].astype(np.int64)*10000000+global_weight[candidates]
 tile=int(candidates[np.argmax(scores)]);chosen[tile]=True;order.append(tile);remaining-=complete[:,tile].astype(np.int32)
 if size in [128,192,256,320,384,448,512,640,768,1024]:
  row=dict(rom_tiles=size,rom_pixel_bytes=size*32,maximum_writable_cells=int(np.max(remaining)),p95_writable_cells=float(np.percentile(remaining,95)),frames_over_32=int(np.count_nonzero(remaining>32)),frames_over_48=int(np.count_nonzero(remaining>48)),frames_over_64=int(np.count_nonzero(remaining>64)))
  reports.append(row);print(row,flush=True)
  (work/f'balanced-{size}.bin').write_bytes(patterns[order].tobytes())
result=dict(frames=len(bg),unique_tile_patterns=len(patterns),method='Greedy minimum-maximum pressure trained on all reference scenes, using stable semantic cube colours, exact palette aliases, aligned world tiles and physical reveal masking. Writable VRAM cells counted without RAM deduplication. Global dictionaries above 192 require validation of Mode 74 per-row banks.',configurations=reports)
(ROOT/'verification/mode74-balanced-dictionary.json').write_text(json.dumps(result,indent=2)+'\n')
