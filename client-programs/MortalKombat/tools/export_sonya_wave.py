"""Prepare Sonya wave pixels and selected physics; does not install assets."""
import hashlib,json,sys
from pathlib import Path
import numpy as np
from PIL import Image
from megadrive_graphics import VDP
from pack_native_sweeps import encode
from capture_reference import EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';B=O/'damage-queues-opt/baseline'
m=json.loads((B/'assets.json').read_text());blob=(B/'MK.DAT').read_bytes();poses=m['poses']+m['combat_poses'];known={};new=[]
front=(O/'FRONT.DAT').read_bytes();extra=(O/'PUNCH_EXTRA.DAT').read_bytes()
def rgb(a):return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*85),-1)
colors=rgb(np.frombuffer(blob[:16],np.uint8).astype(int));lookup=((rgb(np.arange(256))[:,None]-colors[1:])**2).sum(2).argmin(1)+1
for pid,p in enumerate(poses):
 if p['fighter']!='sonya':continue
 w=p['width'];h=p.get('height',84);a=p['offset'];data=blob;off=a
 if a>=len(blob):
  if m['punch_extra']['slot']<=a<m['punch_extra']['slot']+len(extra):data=extra;off=a-m['punch_extra']['slot']
  else:
   region=next(q for q in m['directional_jump_extra'] if q['slot']<=a<a+(w+4)*h<=q['slot']+q['bytes']);data=front;off=region['disk']+a-region['slot']
 known.setdefault((w,h,data[off:off+w*h//2]),pid)
r=json.loads((O/'native-sonya-wave-art-reference.json').read_text());assert r['source_sha256']==EXPECTED
case=next(c for c in r['cases'] if c['target_jump'] is None);assert case['damage']==0
origin=m['walk_origins'][3];steps=[];hashes=[];contact=case['contact'];trace=case['trace']
def world(row):return (row['x']+(row['camera']-65536 if row['camera']>=32768 else row['camera']))*65536+row['xf']
start=case['active']
prior=world(trace[start]);source_motion=[]
for t in range(start,case['ready']):
 row=trace[t];yy=row['y']-(65536 if row['y']>=32768 else 0);floor=row['floor_y']
 height=max(0,((floor-yy)*65536-row['yf'])*4//(7*65536));delta=world(row)-prior;prior=world(row);assert delta%8192==0;dx=delta//8192
 assert -128<=dx<=127 and height<256
 path=R/'build'/case['folder']/f'{t:06}.vdp';assert hashlib.sha256(path.read_bytes()).hexdigest()==next(f['vdp_sha256'] for f in case['frames'] if f['field']==t)
 v=VDP(path)
 # Sprite emission subtracts AB9A/AB9E (ROM $47dc/$47ba). Normalize
 # against the preceding actor state, which removes the camera pan.
 # Animation preparation may add further lag at pose transitions.
 shown=trace[t-1];cam=shown['camera']-(65536 if shown['camera']>=32768 else 0)
 wram=np.frombuffer((R/'build'/case['folder']/f'{t-1:06}.wram').read_bytes(),'<u2');cam_y=int(wram[0xab9e//2]);cam_y-=65536 if cam_y>=32768 else 0
 shown_y=shown['y']-(65536 if shown['y']>=32768 else 0)
 x=row['x']-cam-40;y=origin['crop_top']-63;image=Image.new('RGBA',(768,384))
 for s in reversed(v.sprites()):
  if s['palette']==0 and s['w']>=16:image.alpha_composite(s['image'],(s['x']+224,s['y']+floor-yy+cam_y-16+64))
 rgba=np.asarray(image.crop((x+96,y+64,x+416,y+281)).resize((160,124),Image.Resampling.NEAREST)).astype(int)
 q=(rgba[:,:,0]*7+127)//255|((rgba[:,:,1]*7+127)//255)<<3|((rgba[:,:,2]*3+127)//255)<<6
 pixels=lookup[q].astype(np.uint8);pixels[rgba[:,:,3]==0]=0
 ys,xs=np.nonzero(pixels);left=int(xs.min())&~1;right=(int(xs.max())+2)&~1;top=int(ys.min());bottom=int(ys.max())+1
 trim=pixels[top:bottom,left:right];w=right-left;h=bottom-top;payload=encode(trim);key=(w,h,payload[:w*h//2]);source=known.get(key)
 existing=poses[source] if source is not None and source<len(poses) else new[source-len(poses)] if source is not None else None
 if existing is not None and existing['x_offset']==left-64 and existing.get('y_offset',0)==top-36:pid=source
 else:
  p=dict(width=w,height=h,x_offset=left-64,y_offset=top-36,fighter='sonya',action='native-sonya-wave-prepared',frame=t)
  if source is None:p['payload']=payload.hex()
  else:p['image_alias']=source
  pid=len(poses)+len(new);new.append(p);known[key]=pid
 mirror=np.zeros_like(pixels);mirror[top:bottom,176-right:176-left]=trim[:,::-1]
 hashes.append([hashlib.sha256(a.tobytes()).hexdigest() for a in (pixels,mirror)]);steps.append([pid,height,dx]);source_motion.append([row['x'],row['xf'],row['y'],row['yf'],row['camera']])
report=dict(prepared_only=True,installed=False,source_sha256=EXPECTED,base_pose_count=len(poses),poses=new,steps=steps,field_pixel_sha256=hashes,source_motion=source_motion,source_folder=case['folder'],active=case['active'],start=start,contact=contact,ready=case['ready'],max_height=max(s[1] for s in steps),root_convention='Physics: actor X plus signed AB9A; pixels: preceding-field actor root minus AB9A/AB9E, calibrated against walk-raiden/002110; animation preparation may add further lag',field_alignment='Actual VDP fields; current physics anchor, preceding camera used by sprite emission; standalone preparation, runtime integration not verified')
(O/'native-sonya-wave-art-prepared.json').write_text(json.dumps(report,indent=2));print('New descriptors',len(new),'payloads',sum('payload' in p for p in new),'bytes',sum(len(bytes.fromhex(p.get('payload',''))) for p in new),'aliases',sum('image_alias' in p for p in new),'height',report['max_height'],'fields',len(steps))
