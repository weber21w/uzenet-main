"""Separate the Pit camera background from its live-root victim sprite."""
import json,struct
from pathlib import Path
import numpy as np
from PIL import Image
from megadrive_graphics import VDP

def build_pit_layers(out):
 root=out.parents[1];pal=np.frombuffer((out/'MK.DAT').read_bytes()[:16],np.uint8).astype(int)
 def rgb(a):return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*85),-1)
 lookup=((rgb(np.arange(256))[:,None]-rgb(pal)[1:])**2).sum(2).argmin(1)+1
 def quant(im):
  a=np.asarray(im.resize((160,128),Image.Resampling.NEAREST)).astype(int)
  q=(a[:,:,0]*7+127)//255|((a[:,:,1]*7+127)//255)<<3|((a[:,:,2]*3+127)//255)<<6
  p=lookup[q].astype(np.uint8)
  if a.shape[2]==4:p[a[:,:,3]==0]=0
  return p
 def pack(p):return ((p[:,::2]<<4)|p[:,1::2]).tobytes()
 backgrounds={};actors={};cuts=[]
 for victim in range(7):
  folder=root/f'build/pit-corrected-{victim}';capture=json.loads((folder/'capture.json').read_text());backgrounds[victim]=[];actors[victim]=[];cut=None
  for t,record in enumerate(capture['frames']):
   path=folder/Path(record['file']).with_suffix('.vdp');v=VDP(path)
   ram=path.with_suffix('.wram').read_bytes()
   if t==0:
    hs=int(v.words[((v.r[13]&63)*1024+400)//2]);hs=hs-65536 if hs>=32768 else hs
    origin=(struct.unpack_from('<H',ram,0xcc48)[0]+hs-384)//2
   if t>=20 and cut is None and int(v.vs[0])!=int(v.vs[1]):cut=t*4
   raw=pack(quant(v.background()))
   backgrounds[victim].append([b''.join(raw[(ty*8+r)*80+tx*4:(ty*8+r)*80+tx*4+4] for r in range(8)) for ty in range(16) for tx in range(20)])
   sprites=[s for s in v.sprites() if s['palette']==1 and s['w']>=16]
   pixels=quant(v.sprite_canvas(sprites));ys,xs=np.nonzero(pixels)
   if len(xs):
    x=int(xs.min())&~1;y=int(ys.min());w=((int(xs.max())+2)&~1)-x;h=int(ys.max())+1-y;crop=pixels[y:y+h,x:x+w]
   else:x=origin;y=10;w=2;h=1;crop=np.zeros((1,2),np.uint8)
   actors[victim].append((x-origin,y,w,h,pack(crop)+pack(crop[:,::-1])))
  cuts.append(cut or 80)
 (out/'pit_fixes.h').write_text('static const u8 mk_pit_camera_fields[7] PROGMEM={'+','.join(map(str,cuts))+'};\n')
 return backgrounds,actors
