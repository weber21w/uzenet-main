"""Original deflection, catches, disarms, discard and pickup actor streams."""
import json,struct,hashlib
from pathlib import Path
import numpy as np
from samsho4_combat import action,word,long,trace,FRAME_BYTES
from samsho4_visuals import scene,artwork,add_art

KINDS=[({0x48},1,'weapons-v2'),({0x4a,0x61},2,'weapons-v2'),({0x4b,0x62},2,'weapons-v2'),({0x4c},1,'catches-v2'),({0x4d},1,'catches-v2'),({0x4e,0x4f,0x61,0x62},2,'catches-v2'),({0x2de},1,'weapons-v2'),({0x5b},1,'weapons-v2'),({0x49},2,'light')]

def control_rows(directory):
 d=(directory/'system-control.bin').read_bytes();assert len(d)%1028==0
 return {(c,t):(d[n+4:n+516],d[n+516:n+1028]) for n in range(0,len(d),1028) for c,t in [struct.unpack_from('<HH',d,n)]}

def weapon_rows(directory):
 d=(directory/'weapons.bin').read_bytes();assert len(d)%260==0
 return [(c,t,d[n+4:n+260]) for n in range(0,len(d),260) for c,t in [struct.unpack_from('<HH',d,n)]]

def choose(cases,states,side):
 options=[]
 for case,rows in cases.items():
  begin=0
  while begin<len(rows):
   if action(rows[begin][side+1]) not in states:begin+=1;continue
   end=begin+1
   while end<len(rows) and action(rows[end][side+1]) in states:end+=1
   if action(rows[begin][side+1]) not in (0x61,0x62) and end<len(rows) and action(rows[end][side+1]) in (0,1,2,3,4,5,0x66,0x68):options.append((case,rows,begin,end))
   begin=end
 assert options,('Missing complete original actor stream',states,side)
 return max(options,key=lambda r:r[3]-r[2])

def weapon_art(exp,folder,cases,pointer):
 source=folder/f'weapon-{pointer:08x}'
 if not source.with_suffix('.anchor').exists():
  source=folder.parents[1]/'weapon-art'/folder.name/f'weapon-{pointer:08x}'
 assert source.with_suffix('.anchor').exists(),(source,'Weapon artwork needs a synchronized actor snapshot')
 actor=source.with_suffix('.actor').read_bytes();raw=np.fromfile(source.with_suffix('.bin'),dtype='<u2')
 case,tick=struct.unpack('<HH',source.with_suffix('.origin').read_bytes())
 anchor=source.with_suffix('.anchor').read_bytes()
 owner=source.with_suffix('.owner').read_bytes()
 native,_,_=scene(exp.neo,raw,anchor)
 dx=word(actor,0x2e,True)-word(anchor,0x2e,True)
 height=word(actor,0x32,True)
 left=-(word(actor,0x64,True)+((word(actor,0x5e)>>8)+1)*16) if actor[0xf]&2 else word(actor,0x64,True)
 expected=(100+dx+left,100-height-word(actor,0x66,True))
 root=min(native,key=lambda c:abs(c[2]-expected[0])+abs(c[3]-expected[1]))
 assert abs(root[2]-expected[0])+abs(root[3]-expected[1])<=3,(folder,hex(pointer),'Weapon sprite origin',root,expected)
 colors=[]
 for costume in range(2):
  pixels=raw.copy()
  palette=exp.neo.zankuro_palettes[costume*32:(costume+1)*32] if word(owner,0x1e)==13 else exp.palette_source[(0xa00 if costume else 0x800):(0xa40 if costume else 0x840)]
  for bank in (0x80,0xa0):pixels[bank*16:bank*16+len(palette)]=palette
  colors.append(exp.neo.render(pixels,transparent=True,overscan=True,native_chains=[root]))
 normal,alternate=colors
 bbox=normal.getbbox()
 if bbox is None:
  # Gaira's beads are not drawn while they fly; the snapshot shows only an
  # empty placeholder strip at the object's origin.
  blank=np.zeros((8,8,4),dtype=np.uint8)
  return add_art(exp,((8,8),0,0,(blank,blank))),0,0,dict(pointer=pointer,source_case=case,source_tick=tick,directory=str(source.parent),blank=True)
 art,x,y=artwork((normal,alternate),bbox,100+dx,100,bool(owner[0xf]&2),effect=True)
 # Flight height belongs to the trajectory, not the reusable sprite.
 y+=round(height*15/28)
 return add_art(exp,art),x,y,dict(pointer=pointer,source_case=case,source_tick=tick,directory=str(source.parent),sprite_sha256=hashlib.sha256(source.with_suffix('.bin').read_bytes()).hexdigest(),root=list(root),origin=list(expected))

def add_weapons(exp,base,name):
 if not hasattr(exp,'weapon_clips'):
  exp.weapon_clips=[];exp.weapon_paths=[];exp.weapon_lengths=[];exp.weapon_report={}
 folders={k:base/('weapon-light' if k=='light' else 'weapon-resources-v4')/name for k in ('weapons-v2','catches-v2','light')}
 assert all((p/'complete').exists() for p in folders.values()),(name,'Weapon resources incomplete')
 captures={k:trace(p,1 if k=='light' else 7) for k,p in folders.items()}
 controls={k:control_rows(p) for k,p in folders.items()};weapons={k:weapon_rows(p) for k,p in folders.items()}
 old=exp.direct_directory;stable=getattr(exp,'stable_body_palette',False);exp.stable_body_palette=True
 selected=[];clips=[];proof=[]
 exp.resource_pose_directories=[base/'catches-v2'/name,base/'weapons-v2'/name];exp.resource_pose_fallbacks=[]
 for kind,(states,side,label) in enumerate(KINDS):
  folder=folders[label];exp.direct_directory=folder
  case,rows,begin,end=choose(captures[label],states,side);segment=rows[begin:end]
  start,stop=segment[0][0],segment[-1][0]+1;fields=[r[side+1] for r in segment];events={}
  previous=controls[label].get((case,start-1),controls[label][case,start])[side-1][0xb]&1
  owned=[(t,a) for c,t,a in weapons[label] if c==case and long(a,0xde)==(0x108412 if side==1 else 0x108612)]
  spawn=min((t for t,a in owned if t>=start),default=None)
  for n,r in enumerate(segment):
   bare=controls[label][case,r[0]][side-1][0xb]&1
   if bare and (not previous or n==0):events[n]=events.get(n,0)|128
   if previous and not bare:events[n]=events.get(n,0)|16
   if r[0]==spawn:events[n]=events.get(n,0)|64
   if n and bool(fields[n][0xf]&2)!=bool(fields[n-1][0xf]&2):events[n]=events.get(n,0)|8
   previous=bare
  origin=word(rows[max(0,begin-1)][side+1],0x2e,True)
  entry=exp.add(fields,side=side,events=events,origin=origin,max_dx=127)
  assert entry<255,(name,'Primary weapon clips exceed byte namespace')
  clips.append(entry);selected.append((label,case,rows,begin,end,spawn,side))
  first,count=exp.clips[exp.clip_base+entry];record=exp.frames[first*FRAME_BYTES:(first+count)*FRAME_BYTES]
  proof.append(dict(kind=kind,clip=entry,case=case,start=start,end=stop,source=str(folder),side=side,events=events,spawn=spawn,poses=[struct.unpack_from('<H',record,n+1)[0] for n in range(0,len(record),FRAME_BYTES)],durations=list(record[::FRAME_BYTES])))
 paths=[];path_proof=[];art_cache={}
 for kind in (2,6,5):
  label,case,rows,begin,end,spawn,side=selected[kind];folder=folders[label]
  assert spawn is not None,(name,kind,'Missing original weapon object')
  assert rows[begin][0]<=spawn<rows[end-1][0]+1,(name,kind,'Weapon appears outside owner action')
  origin=word(rows[max(0,begin-1)][side+1],0x2e,True);reverse=bool(rows[begin][side+1][0xf]&2)
  data=bytearray();entries=[]
  for c,t,actor in weapons[label]:
   if c!=case or t<spawn or long(actor,0xde)!=(0x108412 if side==1 else 0x108612):continue
   key=(label,long(actor,0x4e))
   if key not in art_cache:art_cache[key]=weapon_art(exp,folder,captures[label],key[1])
   pose,x,y,source=art_cache[key]
   dx=word(actor,0x2e,True)-origin
   # Zankuro's blade comes to rest 7 pixels up, stuck in the ground.
   rest=word([b for cc,tt,b in weapons[label] if cc==case and long(b,0xde)==long(actor,0xde)][-1],0x32)
   ground=long(actor,0)==0x81bb6 and word(actor,0x32)==rest
   dy=y-round(word(actor,0x32)*15/28)
   if dy < -128:pose|=32768;dy+=256
   assert -128<=dy<=127,(name,kind,'Weapon effect height')
   data.extend(struct.pack('<HhbbB',pose,-dx if reverse else dx,x,dy,int(ground)))
   entries.append(dict(tick=t,pointer=key[1],pose=pose,x=word(actor,0x2e,True),height=word(actor,0x32),ground=ground))
   if ground:break
  assert data and entries[-1]['ground'],(name,kind,'Incomplete weapon flight')
  assert len(entries)<=128,(name,kind,'Flight exceeds packed seven-bit clock')
  paths.append(bytes(data));path_proof.append(dict(kind=kind,origin=origin,reverse=reverse,fields=entries))
 exp.weapon_clips.append(clips);exp.weapon_paths.append(paths);exp.weapon_lengths.append([len(v)//7 for v in paths])
 exp.weapon_report[name]=dict(actions=proof,paths=path_proof,art=[v[3] for v in art_cache.values()],pickup_range=word(exp.p1,0x5ad18),pose_fallbacks=exp.resource_pose_fallbacks,resource_fixture=True,availability_references=[str(base/'weapons-v2'/name),str(base/'catches-v2'/name)],trace_sha256={k:hashlib.sha256((p/'combat.bin').read_bytes()).hexdigest() for k,p in folders.items()})
 exp.direct_directory=old;exp.stable_body_palette=stable;exp.resource_pose_directories=[]
