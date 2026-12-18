"""Root-normalized native fall/recovery analysis, using unchanged sprite scale."""
import json,struct
from pathlib import Path
import numpy as np
from PIL import Image
from megadrive_graphics import VDP
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
m=json.loads((O/'recovery-baseline/assets.json').read_text());blob=(O/'recovery-baseline/MK.DAT').read_bytes();front=(O/'FRONT.DAT').read_bytes()
pal=np.frombuffer(blob[:16],np.uint8).astype(int)
def rgb(a):return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*85),-1)
colors=rgb(pal);lookup=((rgb(np.arange(256))[:,None]-colors[1:])**2).sum(2).argmin(1)+1
def data(a,n):
 if a<len(blob):return blob[a:a+n]
 r=next(r for r in m['directional_jump_extra'] if r['slot']<=a<a+n<=r['slot']+r['bytes'])
 return front[r['disk']+a-r['slot']:r['disk']+a-r['slot']+n]
known={}
for ident in range(len(m['poses'])+len(m['combat_poses'])):
 if ident<len(m['poses']):a=m['pose_offset']+ident*3840;w=48;h=80;x=64;y=36
 else:
  p=m['combat_poses'][ident-len(m['poses'])];a=p['offset'];w=p['width'];h=p.get('height',84);x=64+p['x_offset'];y=36+p.get('y_offset',0)
 raw=np.frombuffer(data(a,w*h//2),np.uint8).reshape(h,w//2);pixels=np.stack((raw>>4,raw&15),-1).reshape(h,w)
 canvas=np.zeros((124,160),np.uint8);canvas[y:y+h,x:x+w]=pixels;known[canvas.tobytes()]=ident
new=[];records=[];native_poses={}
costumes=[VDP(R/f'build/recovery-native-{name}-uppercut/002100.vdp').colors[:16].copy() for name in m['fighters']]
for case in json.loads((O/'recovery-reference.json').read_text())['cases']:
 f=m['fighters'].index(case['fighter']);origin=m['walk_origins'][f];trace=case['trace'];contact=case['contact']
 idle=trace[0][1];ready=next(t for t in range(contact+12,len(trace)-8) if all(r[1]==idle for r in trace[t:t+8]))
 seq=[]
 for t in range(contact,ready):
  r=trace[t]
  yy=r[5]-(65536 if r[5]>32767 else 0);height=max(0,((104-yy)*65536-r[6])*4//(7*65536))
  # The process changes its pose pointer before VDP sprite uploads finish.
  # Sample the last field of this pose run, with that field's own root.
  sample=t
  while sample+1<ready and trace[sample+1][2]==r[2]:sample+=1
  path=R/'build'/case['folder']/f'{2100+sample:06}.vdp';v=VDP(path);v.colors[:16]=costumes[f];r=trace[sample]
  yy=r[5]-(65536 if r[5]>32767 else 0)
  hs=int(v.words[((v.r[13]&63)*1024+400)//2]);hs-=65536 if hs>=32768 else 0
  x=r[3]+hs-origin['x_calibration'];y=origin['crop_top']-63
  canvas=Image.new('RGBA',(768,384))
  for s in reversed(v.sprites()):
   if s['palette']==0 and s['w']>=16:canvas.alpha_composite(s['image'],(s['x']+224,s['y']+104-yy+64))
  a=np.asarray(canvas.crop((x+96,y+64,x+416,y+281)).resize((160,124),Image.Resampling.NEAREST)).astype(int)
  q=(a[:,:,0]*7+127)//255|((a[:,:,1]*7+127)//255)<<3|((a[:,:,2]*3+127)//255)<<6
  pixels=lookup[q].astype(np.uint8);pixels[a[:,:,3]==0]=0;key=pixels.tobytes()
  native_key=(f,case['move'],sample)
  if native_key in native_poses:
   seq.append([native_poses[native_key],height]);continue
  if key not in known:
   known[key]=len(m['poses'])+len(m['combat_poses'])+len(new)
   ys,xs=np.nonzero(pixels);lo=int(xs.min())&~1;hi=(int(xs.max())+2)&~1;top=int(ys.min());bottom=int(ys.max())+1
   trim=pixels[top:bottom,lo:hi];payload=bytearray()
   for view in (trim,trim[:,::-1]):payload.extend(((view[:,::2]<<4)|view[:,1::2]).tobytes())
   for view in (trim,trim[:,::-1]):
    for row in view:
     xx=np.flatnonzero(row);payload.extend((int(xx[0])&~1,(int(xx[-1])+2)&~1) if len(xx) else (0,0))
   shades=np.zeros((124,160),np.uint8)
   for index,shade in [(2,2),(5,3),(7,3),(8,3),(9,1),(11,1),(14,2)]:
    shades[np.all(a[:,:,:3]==v.colors[index],axis=2)&(a[:,:,3]!=0)]=shade
   new.append(dict(width=hi-lo,height=bottom-top,x_offset=lo-64,y_offset=top-36,fighter=case['fighter'],action='recovery',frame=2100+t,payload=payload.hex(),reptile_shades=shades[top:bottom,lo:hi].tobytes().hex()))
  native_poses[native_key]=known[key];seq.append([known[key],height])
 # Contact-sheet of native art; no framebuffer stretching or pose squashing.
 sheet=Image.new('RGB',(160*8,124*4))
 selected=list(range(0,len(seq),max(1,len(seq)//32)))[:32]
 for n,t in enumerate(selected):
  ident=seq[t][0];key=next(k for k,v in known.items() if v==ident)
  sheet.paste(Image.fromarray(colors[np.frombuffer(key,np.uint8).reshape(124,160)].astype(np.uint8)),((n%8)*160,(n//8)*124))
 sheet.save(O/f'recovery-{case["fighter"]}-{case["move"]}.png')
 records.append(dict(fighter=case['fighter'],move=case['move'],contact=contact,ready=ready,fields=ready-contact,steps=seq))
(O/'recovery-art.json').write_text(json.dumps(dict(poses=new,cases=records),indent=2))
print('new poses',len(new),'bytes',sum(len(bytes.fromhex(p['payload'])) for p in new))
