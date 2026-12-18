"""Extract held/released victim fields, reusing padded resident bitmaps exactly."""
import sys,hashlib,itertools,json,struct
from pathlib import Path
import numpy as np
from PIL import Image
from capture_reference import EXPECTED
from megadrive_graphics import VDP
from pack_native_sweeps import encode
R=Path(__file__).resolve().parents[1];O=R/'build/actors';PARTIAL='--partial-subzero' in sys.argv;B=O/('torpedo-partial-opt/baseline' if PARTIAL else 'torpedo-hit-opt/packed')
m=json.loads((B/'assets.json').read_text());blob=(B/'MK.DAT').read_bytes();front=(B/'FRONT.DAT').read_bytes();extra=(B/'PUNCH_EXTRA.DAT').read_bytes();old=m['poses']+m['combat_poses'];new=[];known={};bitmaps={};cases=[]
def rgb(a):return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*85),-1)
colors=rgb(np.frombuffer(blob[:16],np.uint8).astype(int));lookup=((rgb(np.arange(256))[:,None]-colors[1:])**2).sum(2).argmin(1)+1
def tight_key(name,pixels,shades):
 yy,xx=np.nonzero(pixels);l=int(xx.min());r=int(xx.max())+1;t=int(yy.min());b=int(yy.max())+1
 return (name,r-l,b-t,pixels[t:b,l:r].tobytes(),shades[t:b,l:r].tobytes() if name=='scorpion' else b''),(l,t,r,b)
for pid,p in enumerate(old):
 a=p['offset'];w=p['width'];h=p.get('height',84);data=blob;off=a
 if a>=len(blob):
  if m['punch_extra']['slot']<=a<m['punch_extra']['slot']+len(extra):data=extra;off=a-m['punch_extra']['slot']
  else:
   region=next(q for q in m['directional_jump_extra'] if q['slot']<=a<a+(w+4)*h<=q['slot']+q['bytes']);data=front;off=region['disk']+a-region['slot']
 raw=np.frombuffer(data[off:off+w*h//2],np.uint8).reshape(h,w//2);pixels=np.stack((raw>>4,raw&15),-1).reshape(h,w);mask=np.zeros_like(pixels)
 if p['fighter']=='scorpion':
  if not p.get('reptile_shades'):continue
  mask=np.frombuffer(bytes.fromhex(p['reptile_shades']),np.uint8).reshape(h,w)
 if not pixels.any():continue
 key,box=tight_key(p['fighter'],pixels,mask);known.setdefault(key,[]).append((pid,box));bitmaps[pid]=(pixels,mask)
for lethal,filename in ([(True,'native-torpedo-victim-partial-reference.json')] if PARTIAL else [(False,'native-torpedo-victim-reference.json'),(True,'native-torpedo-victim-lethal-reference.json')]):
 ref=json.loads((O/filename).read_text());assert ref['source_sha256']==EXPECTED
 for f,name in enumerate(m['fighters']):
  if PARTIAL and f!=2:continue
  c=next(c for c in ref['cases'] if c['fighter']==name and c['folder']);trace=c['trace'];end=c['terminal']+1 if lethal else c['ready'];steps=[];hashes=[];height=[]
  for t in range(c['contact'],end):
   path=R/'build'/c['folder']/f'{t:06}.vdp';assert hashlib.sha256(path.read_bytes()).hexdigest()==next(q['vdp_sha256'] for q in c['frames'] if q['field']==t)
   v=VDP(path);shown=trace[t-1];signed=lambda n:n-65536 if n>=32768 else n;x=shown['x']-signed(shown['camera'])-40;y=m['walk_origins'][f]['crop_top']-63;image=Image.new('RGBA',(768,384))
   for sprite in reversed(v.sprites()):
    if sprite['palette']==0 and sprite['w']>=16:image.alpha_composite(sprite['image'],(sprite['x']+224,sprite['y']+shown['floor_y']-signed(shown['y'])+signed(shown['camera_y'])-16+64))
   rgba=np.asarray(image.crop((x+96,y+64,x+416,y+281)).resize((160,124),Image.Resampling.NEAREST)).astype(int);q=(rgba[:,:,0]*7+127)//255|((rgba[:,:,1]*7+127)//255)<<3|((rgba[:,:,2]*3+127)//255)<<6
   pixels=lookup[q].astype(np.uint8);pixels[rgba[:,:,3]==0]=0;shades=np.zeros_like(pixels)
   for index,shade in ((2,2),(5,3),(7,3),(8,3),(9,1),(11,1),(14,2)):shades[np.all(rgba[:,:,:3]==v.colors[index],axis=2)&(rgba[:,:,3]!=0)]=shade
   # Canonical source victim faces left. Store the right-facing counterpart.
   for array in (pixels,shades):
    original=array.copy();array[:]=0;array[:,16:]=original[:,:160][:,::-1][:,:144]
   key,(l,top,right,bottom)=tight_key(name,pixels,shades);alias=None;descriptor=None
   for candidate,box in known.get(key,[]):
    p=old[candidate] if candidate<len(old) else new[candidate-len(old)];xx=l-64-box[0];yy=top-36-box[1]
    if xx%2 or 36+yy<0 or 36+yy+p.get('height',84)>124 or 64+xx<0 or 64+xx+p['width']>160:continue
    alias=candidate;descriptor=dict(width=p['width'],height=p.get('height',84),x_offset=xx,y_offset=yy);break
   if descriptor is None:
    left=l&~1;right=(right+1)&~1;trim=pixels[top:bottom,left:right];mask=shades[top:bottom,left:right];descriptor=dict(width=right-left,height=bottom-top,x_offset=left-64,y_offset=top-36,payload=encode(trim).hex())
    if name=='scorpion':descriptor['reptile_shades']=mask.tobytes().hex()
   else:
    descriptor['image_alias']=alias
    if name=='scorpion':descriptor['reptile_alias']=old[alias].get('reptile_alias',alias) if alias<len(old) else new[alias-len(old)].get('reptile_alias',alias)
   descriptor.update(fighter=name,action='native-torpedo-victim',frame=t)
   same=next((pid for pid,p in enumerate(old+new) if p['fighter']==name and p.get('width')==descriptor['width'] and p.get('height',84)==descriptor['height'] and p.get('x_offset',0)==descriptor['x_offset'] and p.get('y_offset',0)==descriptor['y_offset'] and ((alias is not None and (pid==alias or p.get('image_alias')==alias)) or ('payload' in descriptor and p.get('payload')==descriptor['payload']))),None)
   if same is not None:pid=same
   else:
    pid=len(old)+len(new);new.append(descriptor)
    if alias is None:
     w=descriptor['width'];h=descriptor['height'];packed=bytes.fromhex(descriptor['payload'])[:w*h//2];raw=np.frombuffer(packed,np.uint8).reshape(h,w//2);pic=np.stack((raw>>4,raw&15),-1).reshape(h,w);mask=np.frombuffer(bytes.fromhex(descriptor['reptile_shades']),np.uint8).reshape(h,w) if name=='scorpion' else np.zeros_like(pic);k,box=tight_key(name,pic,mask);known.setdefault(k,[]).append((pid,box));bitmaps[pid]=(pic,mask)
   mirror=np.zeros_like(pixels);mirror[:,16:]=pixels[:,::-1][:,:144];hashes.append([hashlib.sha256(a.tobytes()).hexdigest() for a in (pixels,mirror)]);steps.append(pid)
   row=trace[t];height.append(max(0,((row['floor_y']-signed(row['y']))*65536-row['yf'])*4//(7*65536)))
  assert max(height)==0
  hold=c['recoil']-c['contact'];held=[[pid,len(list(group))] for pid,group in itertools.groupby(steps[:hold])];release=[[pid,len(list(group))] for pid,group in itertools.groupby(steps[hold:])]
  world=lambda row,pre:(row[pre+'x']+signed(row['camera']))*65536+row[pre+'xf']
  motion=[[int((world(trace[t],'attacker_')-world(trace[t-1],'attacker_'))//8192),int(((world(trace[t],'')-world(trace[t-1],''))-(world(trace[t],'attacker_')-world(trace[t-1],'attacker_')))//8192)] for t in range(c['contact']+1,c['recoil']+1)]
  cases.append(dict(carry_motion=motion,fighter=name,lethal=lethal,hold_fields=hold,hold_runs=len(held),fields=len(steps),runs=held+release,steps=steps,field_pixel_sha256=hashes,source_folder=c['folder'],contact=c['contact'],recoil=c['recoil'],ready=end));print(name,lethal,'hold',hold,'fields',len(steps),'runs',len(held)+len(release),flush=True)
report=dict(source_sha256=EXPECTED,base_pose_count=len(old),poses=new,cases=cases,root_convention='Preceding actor root minus camera AB9A/AB9E; original palette and mirrored victim orientation')
(O/('native-torpedo-hit-partial-art.json' if PARTIAL else 'native-torpedo-hit-art.json')).write_text(json.dumps(report,indent=2));print('New',len(new),'payloads',sum('payload' in p for p in new),'bytes',sum(len(bytes.fromhex(p.get('payload',''))) for p in new),'table bytes',sum(2+3*len(c['runs']) for c in cases))
