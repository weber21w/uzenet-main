"""Extract exact root-normalized sweep drawings; analyze reuse before packing."""
import hashlib,json,struct
from pathlib import Path
import numpy as np
from PIL import Image
from megadrive_graphics import VDP
from capture_reference import EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';B=O/'sweep-recovery-opt/baseline';m=json.loads((B/'assets.json').read_text());blob=(B/'MK.DAT').read_bytes();front=(B/'FRONT.DAT').read_bytes();extra=(O/'PUNCH_EXTRA.DAT').read_bytes();reference=json.loads((O/'sweep-recovery-reference.json').read_text());assert reference['source_sha256']==EXPECTED
def rgb(a):return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*85),-1)
colors=rgb(np.frombuffer(blob[:16],np.uint8).astype(int));lookup=((rgb(np.arange(256))[:,None]-colors[1:])**2).sum(2).argmin(1)+1
def data(a,n):
 if a<len(blob):return blob[a:a+n]
 if m['punch_extra']['slot']<=a<a+n<=m['punch_extra']['slot']+len(extra):return extra[a-m['punch_extra']['slot']:a-m['punch_extra']['slot']+n]
 region=next(r for r in m['directional_jump_extra'] if r['slot']<=a<a+n<=r['slot']+r['bytes']);return front[region['disk']+a-region['slot']:region['disk']+a-region['slot']+n]
known={};base=len(m['poses']);poses=m['combat_poses']
for ident in range(base+len(poses)):
 if ident<base:a=m['pose_offset']+ident*3840;w=48;h=80;x=64;y=36
 else:
  p=poses[ident-base];a=p['offset'];w=p['width'];h=p.get('height',84);x=64+p['x_offset'];y=36+p.get('y_offset',0)
 raw=np.frombuffer(data(a,w*h//2),np.uint8).reshape(h,w//2);pixels=np.stack((raw>>4,raw&15),-1).reshape(h,w);canvas=np.zeros((124,160),np.uint8);canvas[y:y+h,x:x+w]=pixels;known[canvas.tobytes()]=ident
new=[];cases=[];verified=0
for f,c in enumerate(reference['cases']):
 origin=m['walk_origins'][f];trace=c['trace'];contact=c['contact'];ready=c['ready'];costume=VDP(R/'build'/c['folder']/'002100.vdp').colors[:16].copy();steps=[];previous=None;cache={}
 for t in range(contact,ready):
  row=trace[t];sample=t
  while sample+1<ready and trace[sample+1]['pose']==row['pose']:sample+=1
  if sample not in cache:
   path=R/'build'/c['folder']/f'{2100+sample:06}.vdp';v=VDP(path);sprites=[s for s in v.sprites() if s['palette']==0 and s['w']>=16]
   visible=np.asarray(v.sprite_canvas(sprites));other=np.asarray(v.sprite_canvas([s for s in v.sprites() if s not in sprites]));actual=np.asarray(Image.open(path.with_suffix('.png')).convert('RGB'));mask=(visible[:,:,3]>0)&(other[:,:,3]==0);assert np.array_equal(visible[:,:,:3][mask],actual[mask]),(f,t,'native pixels');verified+=int(mask.sum())
   v.colors[:16]=costume;sample_row=trace[sample];yy=sample_row['y']-(65536 if sample_row['y']>32767 else 0);hs=int(v.words[((v.r[13]&63)*1024+400)//2]);hs-=65536 if hs>=32768 else 0;x=sample_row['x']+hs-origin['x_calibration'];y=origin['crop_top']-63;canvas=Image.new('RGBA',(768,384))
   for s in reversed(v.sprites()):
    if s['palette']==0 and s['w']>=16:canvas.alpha_composite(s['image'],(s['x']+224,s['y']+104-yy+64))
   rgba=np.asarray(canvas.crop((x+96,y+64,x+416,y+281)).resize((160,124),Image.Resampling.NEAREST)).astype(int);q=(rgba[:,:,0]*7+127)//255|((rgba[:,:,1]*7+127)//255)<<3|((rgba[:,:,2]*3+127)//255)<<6;pixels=lookup[q].astype(np.uint8);pixels[rgba[:,:,3]==0]=0;key=pixels.tobytes()
   if key not in known:
    known[key]=base+len(poses)+len(new);ys,xs=np.nonzero(pixels);lo=int(xs.min())&~1;hi=(int(xs.max())+2)&~1;top=int(ys.min());bottom=int(ys.max())+1;trim=pixels[top:bottom,lo:hi];payload=bytearray()
    for view in (trim,trim[:,::-1]):payload.extend(((view[:,::2]<<4)|view[:,1::2]).tobytes())
    for view in (trim,trim[:,::-1]):
     for line in view:
      xx=np.flatnonzero(line);payload.extend((int(xx[0])&~1,(int(xx[-1])+2)&~1) if len(xx) else (0,0))
    p=dict(width=hi-lo,height=bottom-top,x_offset=lo-64,y_offset=top-36,fighter=c['fighter'],action='true-sweep-recovery',frame=2100+sample,payload=payload.hex(),source_sha256=hashlib.sha256(path.read_bytes()).hexdigest())
    if f==6:
     shades=np.zeros((124,160),np.uint8)
     for index,shade in [(2,2),(5,3),(7,3),(8,3),(9,1),(11,1),(14,2)]:shades[np.all(rgba[:,:,:3]==v.colors[index],axis=2)&(rgba[:,:,3]!=0)]=shade
     p['reptile_shades']=shades[top:bottom,lo:hi].tobytes().hex()
    new.append(p)
   cache[sample]=known[key]
  ground=trace[0]['y']*65536+trace[0]['yf'];position=row['y']*65536+row['yf'];height=max(0,(ground-position)*4//(7*65536));gap=(row['x']-row['opponent_x'])*65536+row['xf']-row['opponent_xf'];dx=0 if previous is None else (gap-previous)//8192;previous=gap;assert height<128 and -128<=dx<=127
  steps.append([cache[sample],height,dx])
 cases.append(dict(fighter=c['fighter'],fields=len(steps),steps=steps,sounds=[dict(field=r['field']-contact,native_id=r['sound']) for r in c['events'] if contact<=r['field']<ready]))
 print(c['fighter'],'new poses',sum(p['fighter']==c['fighter'] for p in new),'fields',len(steps),flush=True)
(O/'sweep-recovery-art.json').write_text(json.dumps(dict(source_sha256=EXPECTED,base_pose_count=base+len(poses),poses=new,cases=cases,native_pixels_verified=verified),indent=2));print('new bytes',sum(len(bytes.fromhex(p['payload'])) for p in new),'poses',len(new),flush=True)
