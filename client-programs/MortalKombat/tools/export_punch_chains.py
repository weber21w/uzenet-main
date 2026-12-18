from pose_storage import base_pixels
"""Extract measured alternating-arm chains without changing the installed pack."""
import json
from pathlib import Path
import numpy as np
from PIL import Image
from megadrive_graphics import VDP
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
m=json.loads((O/'assets.json').read_text());blob=(O/'MK.DAT').read_bytes();base=len(m['poses'])
pal=np.frombuffer(blob[:16],np.uint8).astype(int)
def rgb(a):return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*85),axis=-1)
colors=rgb(pal);lookup=((rgb(np.arange(256))[:,None]-colors[1:])**2).sum(axis=2).argmin(axis=1)+1
def unpack(data,w,h):
 a=np.frombuffer(data,np.uint8).reshape(h,w//2);return np.stack((a>>4,a&15),axis=-1).reshape(h,w)
known={}
for i in range(base+len(m['combat_poses'])):
 wide=np.zeros((124,160),np.uint8)
 if i<base:wide[36:116,64:112]=base_pixels(m,blob,i)
 else:
  p=m['combat_poses'][i-base];off=p['offset'];w=p['width'];h=p.get('height',84);x=64+p['x_offset'];y=36+p.get('y_offset',0)
  if off>=len(blob):continue
  wide[y:y+h,x:x+w]=unpack(blob[off:off+w*h//2],w,h)
 known[wide.tobytes()]=i
new=[];records=[]
for f,fighter in enumerate(m['fighters']):
 folder=R/f'build/punch-chain-{fighter}';reference=json.loads((folder/'reference.json').read_text());actions=[]
 for key in (10,1):
  rows=next(c['trace'] for c in reference if c['key']==key and c['interval']==6)
  initial=rows[6 if f==5 else 0][1]
  a=next(t for t,row in enumerate(rows) if row[1]==initial+8)
  b=next(t for t,row in enumerate(rows) if t>a and row[1]==initial+16)
  c=next(t for t,row in enumerate(rows) if t>b and row[1]==initial+8)
  ids=[]
  for frame in range(a,c):
   path=folder/f'{key}-{frame:03}.vdp';v=VDP(path);wram=np.frombuffer(path.with_suffix('.wram').read_bytes(),'<u2')
   origin=m['walk_origins'][f];root=int(wram[0xcb48//2])+int(wram[0xcb4a//2]>=32768)
   hs=int(v.words[((v.r[13]&63)*1024+400)//2]);hs=hs-65536 if hs>=32768 else hs
   x=root+hs-origin['x_calibration'];y=origin['crop_top']-63
   sprites=[s for s in v.sprites() if s['palette']==0 and s['w']>=16 and s['y']>20 and x-48<=s['x']<x+112]
   canvas=Image.new('RGBA',(768,256))
   for sp in reversed(sprites):canvas.alpha_composite(sp['image'],(sp['x']+224,sp['y']))
   rgba=np.asarray(canvas.crop((x+96,y,x+416,y+217)).resize((160,124),Image.Resampling.NEAREST)).astype(int)
   q=(rgba[:,:,0]*7+127)//255|((rgba[:,:,1]*7+127)//255)<<3|((rgba[:,:,2]*3+127)//255)<<6
   pixels=lookup[q].astype(np.uint8);pixels[rgba[:,:,3]==0]=0;token=pixels.tobytes()
   if token not in known:
    ys,xs=np.where(pixels!=0);lo=int(xs.min())&~1;hi=(int(xs.max())+2)&~1;top=int(ys.min());bottom=int(ys.max())+1
    trim=pixels[top:bottom,lo:hi];payload=bytearray()
    for view in (trim,trim[:,::-1]):payload.extend(((view[:,::2]<<4)|view[:,1::2]).tobytes())
    for view in (trim,trim[:,::-1]):
     for row in view:
      cols=np.flatnonzero(row);payload.extend((int(cols[0])&~1,(int(cols[-1])+2)&~1) if len(cols) else (0,0))
    known[token]=base+len(m['combat_poses'])+len(new)
    record=dict(width=hi-lo,height=bottom-top,x_offset=lo-64,y_offset=top-36,fighter=fighter,action='punch-chain',key=key,frame=frame,payload=payload.hex())
    if f==6:
     shades=np.zeros(pixels.shape,np.uint8)
     for index,shade in [(2,2),(5,3),(7,3),(8,3),(9,1),(11,1),(14,2)]:shades[np.all(rgba[:,:,:3]==v.colors[index],axis=2)&(rgba[:,:,3]!=0)]=shade
     shades[pixels==0]=0;record['reptile_shades']=shades[top:bottom,lo:hi].tobytes().hex()
    new.append(record)
   ids.append(known[token])
  actions.append(dict(branch=a-(6 if f==5 else 0),lengths=[b-a,c-b],poses=ids))
 records.append(actions)
 print(fighter,[(r['branch'],r['lengths']) for r in actions],flush=True)
(O/'punch-chain-art.json').write_text(json.dumps(dict(poses=new,sequences=records),indent=2))
print('new poses',len(new),'bytes',sum(len(bytes.fromhex(p['payload'])) for p in new))
