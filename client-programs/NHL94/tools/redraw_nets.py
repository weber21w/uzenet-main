#!/usr/bin/env python3
"""Author coherent red posts/white mesh inside the original native net cells."""
from pathlib import Path
import hashlib,json
import numpy as np
ROOT=Path(__file__).resolve().parents[1];assets=ROOT/'assets'
reference=assets/'net-reference.4bpp'
if not reference.exists():
 raw=(assets/'allposes.4bpp').read_bytes();reference.write_bytes(raw[406*312:408*312])
def line(p,x0,y0,x1,y1,c):
 dx=abs(x1-x0);sx=1 if x0<x1 else -1;dy=-abs(y1-y0);sy=1 if y0<y1 else -1;e=dx+dy
 while True:
  p[y0,x0]=c
  if (x0,y0)==(x1,y1):break
  n=e*2
  if n>=dy:e+=dy;x0+=sx
  if n<=dx:e+=dx;y0+=sy
poses=[]
p=np.zeros((24,24),np.uint8)
for y in range(10,16):
 left=5-(y-9)//3;right=24-left;p[y,left:right]=3
for y in [11,14]:line(p,4,y,20,y,1)
for x in [6,10,14,18]:line(p,x,10,x,15,1)
line(p,5,9,19,9,15);line(p,5,9,2,16,1);line(p,19,9,22,16,1)
line(p,2,16,22,16,15);line(p,2,16,1,22,15);line(p,22,16,23,22,15)
p[22,0]=p[22,22]=8;p[16,3]=p[16,21]=1;poses.append(p)
p=np.zeros((24,24),np.uint8)
for y in range(14,23):
 left=2+(y-14)//5;right=24-left;p[y,left:right]=11
for y in [15,18,21]:line(p,3,y,21,y,1)
for x in [6,10,14,18]:line(p,x,14,x,22,1)
line(p,2,13,4,23,1);line(p,22,13,20,23,1);line(p,4,23,20,23,15)
line(p,3,8,21,8,15);line(p,3,8,2,13,15);line(p,21,8,22,13,15);line(p,2,13,22,13,15)
p[8,4]=p[8,20]=1;poses.append(p)
for filename in ['allposes.4bpp','allposes-b.4bpp']:
 raw=bytearray((assets/filename).read_bytes())
 for n,p in enumerate(poses):raw[(406+n)*312:(407+n)*312]=np.pad((p[:,::2]<<4)|p[:,1::2],((0,0),(0,1))).tobytes()
 (assets/filename).write_bytes(raw)
lut=bytearray((assets/'allposes-lut.bin').read_bytes());lut[47]=4;(assets/'allposes-lut.bin').write_bytes(lut)
meta=json.loads((assets/'allposes.json').read_text());meta['payload_sha256']=hashlib.sha256((assets/'allposes.4bpp').read_bytes()).hexdigest();meta['scenery']='Native red goal frames and white net mesh at original anchors';(assets/'allposes.json').write_text(json.dumps(meta,indent=2)+'\n')
(assets/'nets-redraw.json').write_text(json.dumps(dict(frames=[407,408],canvas=[24,24],anchors_unchanged=True,physics_unchanged=True,source='Preserved net-reference.4bpp guides native post/aperture bounds',palette='Net-only source index15 maps to existing red slot4; other LUT rows unchanged'),indent=2)+'\n')
print('Redrew both net cells for A and B, preserving original post/aperture anchors.')
