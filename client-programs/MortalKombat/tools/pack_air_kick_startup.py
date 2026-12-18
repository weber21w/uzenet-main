"""Fit native kick preparation frames into obsolete generic-throw storage.

Normal throws use the paired throw stream; its poses and every other live image
are protected. Descriptor count and MK.DAT length stay fixed. Jump silhouettes
become live-jump sentinels, avoiding a baked jump-phase or position change.
"""
import hashlib,json,re,struct
from pathlib import Path
import numpy as np
from PIL import Image
from megadrive_graphics import VDP
R=Path(__file__).resolve().parents[1];O=R/'build/actors';B=O/'startup-opt/baseline'
m=json.loads((B/'assets.json').read_text());blob=bytearray((B/'MK.DAT').read_bytes());poses=m['combat_poses'];base=len(m['poses'])
def flat(v):
 if isinstance(v,int):yield v
 elif isinstance(v,list):
  for x in v:yield from flat(x)
live=set(range(base))
for key in ('sequences','walk_sequences','combat_sequences'):live.update(flat(m[key]))
for key in ('ending_sequences','movement_sequences','mechanics_sequences','strike_sequences','dizzy_sequences','close_sequences','directional_jump_sequences','recovery_sequences','punch_chain_sequences','movement_runtime_sequences'):
 for group in m.get(key,[]):
  for action,seq in enumerate(group):
   if key=='mechanics_sequences' and action==5:continue
   live.update(s[0] for s in seq)
for rows in m['throw_rows']:live.update(s[0] for s in rows)
for key in ('slide_pose_ids','directional_kick_poses','recovery_rise_poses'):live.update(flat(m[key]))
live.update(range(1048,1064))
for p in list((R/'actor_video').glob('*.c'))+list((R/'actor_video').glob('*.inc')):live.update(map(int,re.findall(r'\b\d+\b',p.read_text())))
legacy={s[0] for group in m['mechanics_sequences'] for s in group[5]}
retired=sorted(legacy-live);assert len(retired)>=14
old_regions=[(poses[i-base]['offset'],poses[i-base]['offset']+(poses[i-base]['width']+4)*poses[i-base].get('height',84)) for i in retired+m['directional_kick_poses']]
safe=int(m['combat_sequences'][0][2][0])
for i in retired:poses[i-base]=dict(poses[safe-base])
for f in range(7):
 safe_f=int(m['combat_sequences'][f][2][0]);m['mechanics_sequences'][f][5]=[[safe_f,t] for _,t in m['mechanics_sequences'][f][5]]
header=(O/'mechanics_assets.h').read_text();table=int(re.search(r'MK_MECHANICS_TABLE (\d+)',header)[1]);offsets=json.loads(re.search(r'mk_mechanics_offsets[^=]*=(.*);',header)[1].replace('{','[').replace('}',']'))
for f in range(7):
 a=table+offsets[f][5]*3
 blob[a:a+3*len(m['mechanics_sequences'][f][5])]=b''.join(struct.pack('<HB',*s) for s in m['mechanics_sequences'][f][5])
def rgb(a):return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*85),-1)
colors=rgb(np.frombuffer(blob[:16],np.uint8).astype(int));lookup=((rgb(np.arange(256))[:,None]-colors[1:])**2).sum(2).argmin(1)+1
def body(v):
 sprites=[s for s in v.sprites() if s['palette']==0 and s['w']>=16]
 canvas=v.sprite_canvas([dict(s,x=s['x']+224,y=s['y']+128) for s in sprites],768,512)
 a=np.asarray(canvas);ys,xs=np.nonzero(a[:,:,3]);return hashlib.sha256(a[ys.min():ys.max()+1,xs.min():xs.max()+1].tobytes()).hexdigest(),sprites
available=iter(retired);new=[];sequences=[];reports=[];pixel_checks=0
for f,name in enumerate(m['fighters']):
 jump=set()
 for direction in ('forward','backward'):
  for p in sorted((R/f'build/physics-{name}-{direction}-clear').glob('*.vdp')):
   if 2340<=int(p.stem)<=2410:jump.add(body(VDP(p))[0])
 frames=[]
 for t in range(32,48):
  path=R/f'build/air-kick-startup-{name}-0/{t:06d}.vdp';v=VDP(path);key,sprites=body(v)
  other=np.asarray(v.sprite_canvas([s for s in v.sprites() if s not in sprites]));visible=np.asarray(v.sprite_canvas(sprites));actual=np.asarray(Image.open(path.with_suffix('.png')))
  mask=(visible[:,:,3]!=0)&(other[:,:,3]==0);assert np.array_equal(visible[:,:,:3][mask],actual[mask]),(name,t,'native pixels');pixel_checks+=int(mask.sum())
  low=VDP(R/f'build/air-kick-startup-{name}-1/{t:06d}.vdp');assert body(low)[0]==key,(name,t,'kick buttons differ')
  ram=path.with_suffix('.wram').read_bytes();word=lambda a:struct.unpack_from('<H',ram,a)[0];origin=m['walk_origins'][f]
  hs=int(v.words[((v.r[13]&63)*1024+400)//2]);hs=hs-65536 if hs>=32768 else hs;root=word(0xcb48)+hs-origin['x_calibration']
  canvas=Image.new('RGBA',(768,256))
  for s in reversed(sprites):canvas.alpha_composite(s['image'],(s['x']+224,s['y']+104-word(0xcb4c)))
  rgba=np.asarray(canvas.crop((root+96,origin['crop_top']-63,root+416,origin['crop_top']+154)).resize((160,124),Image.Resampling.NEAREST)).astype(int)
  q=(rgba[:,:,0]*7+127)//255|((rgba[:,:,1]*7+127)//255)<<3|((rgba[:,:,2]*3+127)//255)<<6;pixels=lookup[q].astype(np.uint8);pixels[rgba[:,:,3]==0]=0
  frames.append((key,key in jump,pixels,rgba,v,t))
 final=frames[-1][0];ids={final:m['directional_kick_poses'][f]};seq=[]
 for key,is_jump,pixels,rgba,v,t in frames:
  if is_jump:seq.append(0);continue
  if key not in ids:ids[key]=next(available)
  ident=ids[key];seq.append(ident)
  if any(i==ident for i,_,_ in new):continue
  ys,xs=np.nonzero(pixels);x=int(xs.min())&~1;y=int(ys.min());w=((int(xs.max())+2)&~1)-x;h=int(ys.max())+1-y;trim=pixels[y:y+h,x:x+w];data=bytearray()
  for view in (trim,trim[:,::-1]):data.extend(((view[:,::2]<<4)|view[:,1::2]).tobytes())
  for view in (trim,trim[:,::-1]):
   for row in view:
    xx=np.flatnonzero(row);data.extend((int(xx[0])&~1,(int(xx[-1])+2)&~1) if len(xx) else (0,0))
  p=dict(width=w,height=h,x_offset=x-64,y_offset=y-36,fighter=name,action='directional-kick-startup',frame=t,capture=f'air-kick-startup-{name}-0',source_sha256=hashlib.sha256((R/f'build/air-kick-startup-{name}-0/{t:06d}.vdp').read_bytes()).hexdigest())
  if f==6:
   shades=np.zeros(pixels.shape,np.uint8)
   for index,shade in [(2,2),(5,3),(7,3),(8,3),(9,1),(11,1),(14,2)]:shades[np.all(rgba[:,:,:3]==v.colors[index],axis=2)&(rgba[:,:,3]!=0)]=shade
   p['reptile_shades']=shades[y:y+h,x:x+w].tobytes().hex()
  new.append((ident,p,bytes(data)))
 sequences.append(seq);reports.append(dict(fighter=name,sequence=seq,new_silhouettes=len(ids),jump_fields=sum(x==0 for x in seq)))
 print(name,seq,flush=True)
# Only explicitly retired image spans are writable. Subtract every other image
# and all live table spans, including compact strike rules and recovery data.
allowed=np.zeros(len(blob),dtype=bool)
for a,z in [*m.get('reclaimed_sprite_regions',[]),*old_regions]:allowed[a:z]=True
for ident,p in enumerate(poses,base):
 if ident in {i for i,_,_ in new}:continue
 a=p['offset'];allowed[a:min(len(blob),a+(p['width']+4)*p.get('height',84))]=False
allowed[:4096]=False
allowed[m['throw_directory']:m['throw_directory']+len(poses)*8]=False
allowed[m['movement_table']:m['movement_table']+m['movement_table_bytes']]=False
strike=(O/'strike_compact.h').read_text();a=int(re.search(r'MK_STRIKE_PACKED (\d+)',strike)[1]);z=int(re.search(r'MK_STRIKE_RULES (\d+)',strike)[1])+56*4;allowed[a:z]=False
recovery=(O/'recovery_assets.h').read_text();addresses=json.loads(re.search(r'mk_recovery_addresses[^=]*=(.*);',recovery)[1].replace('{','[').replace('}',']'));lengths=json.loads(re.search(r'mk_recovery_lengths[^=]*=(.*);',recovery)[1].replace('{','[').replace('}',']'))
for a,n in zip([v for row in addresses for v in row],[v for row in lengths for v in row]):allowed[a:a+n*4]=False
free=[];start=None
for i,value in enumerate(np.append(allowed,False)):
 if value and start is None:start=i
 if not value and start is not None:free.append([start,i]);start=None
total=sum(z-a for a,z in free)
for ident,p,data in sorted(new,key=lambda v:-len(v[2])):
 span=next((s for s in sorted(free,key=lambda s:s[1]-s[0]) if s[1]-s[0]>=len(data)),None);assert span is not None,(ident,len(data),'no retired storage')
 a=span[0];span[0]+=len(data);blob[a:a+len(data)]=data;p['offset']=a;poses[ident-base]=p
directory=m['throw_directory'];blob[directory:directory+len(poses)*8]=b''.join(struct.pack('<IBbBb',p['offset'],p['width'],p['x_offset'],p.get('height',84),p.get('y_offset',0)) for p in poses)
m['directional_kick_startup_sequences']=sequences;m['retired_generic_throw_poses']=retired
assert len(blob)==len((B/'MK.DAT').read_bytes())
(O/'MK.DAT').write_bytes(blob);(O/'assets.json').write_text(json.dumps(m,indent=2))
(O/'air-kick-startup-art.json').write_text(json.dumps(dict(cases=reports,retired_generic_throw_poses=retired,new_pose_ids=[i for i,_,_ in new],art_bytes=sum(len(b) for _,_,b in new),free_bytes_before=total,native_pixels_verified=pixel_checks,descriptor_count=len(poses),combat_bytes=len(blob)),indent=2))
print('Art bytes',sum(len(b) for _,_,b in new),'retired space',total,flush=True)

