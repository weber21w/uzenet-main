"""Correct diagonal kick and Raiden cast art using complete native body sprites."""
import json,re,struct
from pathlib import Path
import numpy as np
from PIL import Image
from megadrive_graphics import VDP
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
m=json.loads((O/'assets.json').read_text());b=bytearray((O/'MK.DAT').read_bytes());poses=m['combat_poses'];base=len(m['poses'])
assert 'directional_kick_poses' not in m,'Run after the full combat exporters, or restore the saved baseline'
palette=np.frombuffer(b[:16],np.uint8).astype(int)
def rgb(a):return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*85),-1)
colors=rgb(palette);lookup=((rgb(np.arange(256))[:,None]-colors[1:])**2).sum(2).argmin(1)+1
retired=[745,746,747,748,749,750,772,773,774];slots=retired[:6]+m['retired_jump_pose_ids'][:1]
assert slots==[745,746,747,748,749,750,644], 'Runtime compact kick-ID mapping must match'
regions=[(m['movement_table']+m['movement_table_bytes'],964000)]
for ident in retired+[944]:
 p=poses[ident-base];regions.append((p['offset'],p['offset']+(p['width']+4)*p.get('height',84)))
m['reclaimed_sprite_regions']=m.get('reclaimed_sprite_regions',[])+regions
# Cage extra uses StrikePose; Kano throws use ThrowPose and the paired throw stream.
for key in ('ending_sequences','movement_sequences','strike_sequences','dizzy_sequences','close_sequences','directional_jump_sequences'):
 assert not set(retired)&{s[0] for actions in m[key] for seq in actions for s in seq}
assert not set(retired)&{s[0] for rows in m['throw_rows'] for s in rows}
for ident in retired:poses[ident-base]=dict(poses[0])
occupied=[(p['offset'],p['offset']+(p['width']+4)*p.get('height',84)) for i,p in enumerate(poses) if i+base!=944]
free=[]
for lo,hi in sorted(regions):
 mask=np.ones(hi-lo,dtype=bool)
 for a,z in occupied:
  if z>lo and a<hi:mask[max(a,lo)-lo:min(z,hi)-lo]=False
 start=None
 for k,v in enumerate(np.append(mask,False)):
  if v and start is None:start=lo+k
  if not v and start is not None:free.append([start,lo+k]);start=None
merged=[]
for lo,hi in free:
 if merged and lo<=merged[-1][1]:merged[-1][1]=max(hi,merged[-1][1])
 else:merged.append([lo,hi])
free=merged
new=[]
for f,name in enumerate(m['fighters']):
 path=R/f'build/jump-kick-{name}/002368.vdp';v=VDP(path);ram=path.with_suffix('.wram').read_bytes();word=lambda a:struct.unpack_from('<H',ram,a)[0]
 origin=m['walk_origins'][f];hs=int(v.words[((v.r[13]&63)*1024+400)//2]);hs=hs-65536 if hs>=32768 else hs
 root=word(0xcb48)+hs-origin['x_calibration'];canvas=Image.new('RGBA',(768,256))
 for s in reversed(v.sprites()):
  if s['palette']==0 and s['w']>=16:canvas.alpha_composite(s['image'],(s['x']+224,s['y']+104-word(0xcb4c)))
 new.append((slots[f],f,'directional-kick',canvas.crop((root+96,origin['crop_top']-63,root+416,origin['crop_top']+154)).resize((160,124),Image.Resampling.NEAREST)))
v=VDP(R/'build/mechanics-raiden/003110.vdp');ram=(R/'build/mechanics-raiden/003110.wram').read_bytes();origin=m['walk_origins'][4];hs=int(v.words[((v.r[13]&63)*1024+400)//2]);hs=hs-65536 if hs>=32768 else hs
root=struct.unpack_from('<H',ram,0xcb48)[0]+hs-origin['x_calibration'];canvas=Image.new('RGBA',(768,256))
for s in reversed(v.sprites()):
 if s['palette']==0 and s['id']>=4 and s['w']>=16:canvas.alpha_composite(s['image'],(s['x']+224,s['y']))
new.append((944,4,'projectile',canvas.crop((root+96,origin['crop_top']-63,root+416,origin['crop_top']+154)).resize((160,124),Image.Resampling.NEAREST)))
payloads=[]
for ident,f,action,im in new:
 a=np.asarray(im).astype(int);q=(a[:,:,0]*7+127)//255|((a[:,:,1]*7+127)//255)<<3|((a[:,:,2]*3+127)//255)<<6
 pixels=lookup[q].astype(np.uint8);pixels[a[:,:,3]==0]=0
 ys,xs=np.nonzero(pixels);x=int(xs.min())&~1;y=int(ys.min());w=(int(xs.max())+2&~1)-x;h=int(ys.max())+1-y;trim=pixels[y:y+h,x:x+w]
 data=bytearray()
 for view in (trim,trim[:,::-1]):data.extend(((view[:,::2]<<4)|view[:,1::2]).tobytes())
 for view in (trim,trim[:,::-1]):
  for row in view:
   xx=np.flatnonzero(row);data.extend((int(xx[0])&~1,(int(xx[-1])+2)&~1) if len(xx) else (0,0))
 payloads.append((ident,dict(width=w,height=h,x_offset=x-64,y_offset=y-36,fighter=m['fighters'][f],action=action,frame=2368 if action=='directional-kick' else 3110),data))
 Image.fromarray(colors[pixels].astype(np.uint8)).resize((640,496),Image.Resampling.NEAREST).save(O/f'{action}-{f}.png')
pending=sorted(payloads,key=lambda v:-len(v[2]))
def place(index):
 if index==len(pending):return []
 n=len(pending[index][2])
 for j,span in enumerate(free):
  if span[1]-span[0]<n:continue
  span[0]+=n;rest=place(index+1);span[0]-=n
  if rest is not None:return [j]+rest
 return None
placements=place(0);assert placements is not None,('sprite storage',[(a,len(c)) for a,b,c in pending],free)
for (ident,p,data),j in zip(pending,placements):
 span=free[j]
 p['offset']=span[0];span[0]+=len(data);b[p['offset']:span[0]]=data;poses[ident-base]=p
directory=m['throw_directory'];b[directory:directory+len(poses)*8]=b''.join(struct.pack('<IBbBb',p['offset'],p['width'],p['x_offset'],p.get('height',84),p.get('y_offset',0)) for p in poses)
m['directional_kick_poses']=slots;m['retired_jump_pose_ids']=[x for x in m['retired_jump_pose_ids'] if x not in slots];m['raiden_cast_body_sprite_start']=4
(O/'combat_art_fixes.h').write_text('static const u16 mk_directional_kick_poses[7] PROGMEM={'+','.join(map(str,slots))+'};\n')
(O/'MK.DAT').write_bytes(b);(O/'assets.json').write_text(json.dumps(m,indent=2));print('Corrected art bytes',sum(len(x[2]) for x in payloads))
