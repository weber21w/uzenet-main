#!/usr/bin/env python3
"""Evaluate a camera-aligned native board map with palette/wipe semantics."""
from pathlib import Path
import gzip,json
import numpy as np
ROOT=Path(__file__).resolve().parents[2];work=ROOT/'build/mode74'
with gzip.open(work/'world-templates.bin.gz','rb') as f:bg=np.frombuffer(f.read(),dtype=np.uint8).copy().reshape(-1,289,32)
with gzip.open(work/'frames.bin.gz','rb') as f:images=np.frombuffer(f.read(),dtype=np.uint8).reshape(-1,128,64)
meta=np.fromfile(work/'extra.bin',dtype='<i2').reshape(-1,10)
assert len(images)==len(bg)==len(meta)==4095
full=np.empty_like(bg);visible=np.zeros((len(bg),289),dtype=bool)
for i,m in enumerate(meta):
 colors=list(map(int,m[:3]));fx=int(m[3])&7;fy=int(m[4])&7;clear=int(m[5]);cut=max(0,min(128,int(m[6])))
 # Stable semantic slots for clear, three cube colours and the two faces.
 # Duplicate RGB values share one slot; every remaining Pico colour is then
 # assigned a free slot, retaining all sixteen colours without approximation.
 role_rgb={0:clear,1:colors[0],2:colors[1],3:colors[2],5:5,6:6}
 mapping={};roles={};used=set()
 for slot,c in role_rgb.items():
  if c not in mapping:mapping[c]=slot;used.add(slot)
  roles[slot]=mapping[c]
 free=[c for c in range(16) if c not in used]
 for c in range(16):
  if c not in mapping:mapping[c]=free.pop(0)
 assert sorted(mapping.values())==list(range(16))
 lut=np.array([(mapping[b>>4]<<4)|mapping[b&15] for b in range(256)],dtype=np.uint8)
 template_rgb=np.array([(role_rgb.get(b>>4,b>>4)<<4)|role_rgb.get(b&15,b&15) for b in range(256)],dtype=np.uint8)
 template_native=np.array([(roles.get(b>>4,b>>4)<<4)|roles.get(b&15,b&15) for b in range(256)],dtype=np.uint8)
 rows=template_rgb[bg[i]].reshape(17,17,8,4).transpose(0,2,1,3).reshape(136,68)
 pix=np.empty((136,136),dtype=np.uint8);pix[:,::2]=rows>>4;pix[:,1::2]=rows&15
 image=np.empty((128,128),dtype=np.uint8);image[:,::2]=images[i]>>4;image[:,1::2]=images[i]&15
 # A native foreground clip stops at the reveal edge. The physical scanline
 # selector outputs solid black below it, so hidden tile rows need no pool.
 pix[fy:fy+cut,fx:fx+128]=image[:cut]
 packed=(pix[:,::2]<<4)|pix[:,1::2]
 full[i]=lut[packed.reshape(17,8,17,4).transpose(0,2,1,3).reshape(289,32)]
 bg[i]=template_native[bg[i]]
 for ty in range(17):
  for tx in range(17):visible[i,ty*17+tx]=(tx*8<fx+128 and tx*8+8>fx and ty*8<fy+cut and ty*8+8>fy)
np.savez_compressed(work/'semantic-tiles.npz',background=bg,complete=full,visible=visible)
bgtiles=bg.view('V32').reshape(len(bg),289);fulltiles=full.view('V32').reshape(len(bg),289)
bgp,bgc=np.unique(bgtiles[visible],return_counts=True);fullp,fullc=np.unique(fulltiles[visible],return_counts=True)
bgorder=bgp[np.argsort(bgc)[::-1]];fullorder=fullp[np.argsort(fullc)[::-1]]
def stats(values):return dict(maximum=int(max(values)),p95=float(np.percentile(values,95)),median=float(np.median(values)),frames_over_32=int(sum(x>32 for x in values)),frames_over_48=int(sum(x>48 for x in values)),frames_over_64=int(sum(x>64 for x in values)))
cases=[]
for budget in [192,256,384,512,768]:
 for style in ['background','full','mixed']:
  if style=='background':dictionary=bgorder[:budget]
  elif style=='full':dictionary=fullorder[:budget]
  else:
   part=budget*3//4;selected=list(bgorder[:part]);seen=set(x.tobytes() for x in selected)
   for tile in fullorder:
    if tile.tobytes() not in seen:selected.append(tile);seen.add(tile.tobytes())
    if len(selected)==budget:break
   dictionary=np.array(selected,dtype='V32')
  bgmiss=np.sum(~np.isin(bgtiles,dictionary)&visible,axis=1)
  allmiss=np.sum(~np.isin(fulltiles,dictionary)&visible,axis=1)
  cases.append(dict(rom_tiles=budget,rom_pixel_bytes=budget*32,dictionary=style,background_cells=stats(bgmiss),complete_cells=stats(allmiss)))
  if budget==192 and style=='mixed':(work/'world-dictionary-192.bin').write_bytes(dictionary.tobytes())
report=dict(frames=len(bg),background_patterns=len(bgp),complete_patterns=len(fullp),method='32-byte world-aligned native tiles; stable semantic cube roles with exact alias-aware bijective palette mapping; foreground clipped at reveal edge; physical black scanlines below wipe. Counts writable VRAM cells, without RAM deduplication. Dictionaries beyond 192 still require bank-selection validation.',cases=cases)
(ROOT/'verification/mode74-semantic-dictionary.json').write_text(json.dumps(report,indent=2)+'\n')
for c in cases:print(c['rom_tiles'],c['dictionary'],c['background_cells']['maximum'],c['complete_cells']['maximum'],c['complete_cells']['p95'])
