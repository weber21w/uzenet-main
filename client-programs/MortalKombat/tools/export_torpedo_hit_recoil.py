"""Extract the attacker's actual normal/lethal landed-torpedo recoil fields."""
import sys,hashlib,json
from pathlib import Path
import numpy as np
from PIL import Image
from capture_reference import EXPECTED
from megadrive_graphics import VDP
from pack_native_sweeps import encode

R=Path(__file__).resolve().parents[1];O=R/'build/actors';PARTIAL='--partial-subzero' in sys.argv;B=O/('torpedo-partial-opt/baseline' if PARTIAL else 'torpedo-hit-recoil-opt/baseline')
m=json.loads((B/'assets.json').read_text());blob=(B/'MK.DAT').read_bytes();front=(B/'FRONT.DAT').read_bytes();extra=(B/'PUNCH_EXTRA.DAT').read_bytes();old=m['poses']+m['combat_poses'];new=[];known={};cases=[]
def rgb(a):return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*85),-1)
colors=rgb(np.frombuffer(blob[:16],np.uint8).astype(int));lookup=((rgb(np.arange(256))[:,None]-colors[1:])**2).sum(2).argmin(1)+1
def tight(a):
 yy,xx=np.nonzero(a);l=int(xx.min());r=int(xx.max())+1;t=int(yy.min());b=int(yy.max())+1
 return (r-l,b-t,a[t:b,l:r].tobytes()),(l,t,r,b)
for pid,p in enumerate(old):
 if p['fighter']!='raiden':continue
 a=p['offset'];w=p['width'];h=p.get('height',84);data=blob;offset=a
 if a>=len(blob):
  if m['punch_extra']['slot']<=a<m['punch_extra']['slot']+len(extra):data=extra;offset=a-m['punch_extra']['slot']
  else:
   q=next(q for q in m['directional_jump_extra'] if q['slot']<=a<a+(w+4)*h<=q['slot']+q['bytes']);data=front;offset=q['disk']+a-q['slot']
 raw=np.frombuffer(data[offset:offset+w*h//2],np.uint8).reshape(h,w//2);pic=np.stack((raw>>4,raw&15),-1).reshape(h,w)
 if pic.any():key,box=tight(pic);known.setdefault(key,[]).append((pid,box))
blocked=json.loads((O/'native-torpedo-reference.json').read_text());canonical=next(c for c in blocked['cases'] if c['folder']=='native-torpedo-block-140');palette=VDP(R/'build'/canonical['folder']/f"{canonical['contact']:06}.vdp").colors[:16]
signed=lambda n:n-65536 if n>=32768 else n
world=lambda q:(q['attacker_x']+signed(q['camera']))*65536+q['attacker_xf']
for lethal,filename in ([(True,'native-torpedo-victim-partial-reference.json')] if PARTIAL else [(False,'native-torpedo-victim-reference.json'),(True,'native-torpedo-victim-lethal-reference.json')]):
 ref=json.loads((O/filename).read_text());assert ref['source_sha256']==EXPECTED
 for f,name in enumerate(m['fighters']):
  if PARTIAL and f!=2:continue
  c=next(c for c in ref['cases'] if c['fighter']==name and c['folder']);trace=c['trace'];steps=[];hashes=[];raw_hashes=[]
  for t in range(c['recoil'],c['attacker_ready']):
   row=trace[t];path=R/'build'/c['folder']/f'{t:06}.vdp';assert hashlib.sha256(path.read_bytes()).hexdigest()==next(q['vdp_sha256'] for q in c['frames'] if q['field']==t)
   v=VDP(path);image=Image.new('RGBA',(768,384));shown=trace[t-1];x=shown['attacker_x']-signed(shown['camera'])-40;y=m['walk_origins'][4]['crop_top']-63
   for sprite in reversed(v.sprites()):
    if sprite['palette']==1 and sprite['w']>=16:image.alpha_composite(sprite['image'],(sprite['x']+224,sprite['y']+shown['attacker_floor']-signed(shown['attacker_y'])+signed(shown['camera_y'])-16+64))
   rgba=np.asarray(image.crop((x+96,y+64,x+416,y+281)).resize((160,124),Image.Resampling.NEAREST)).copy();raw_hashes.append(hashlib.sha256(rgba.tobytes()).hexdigest())
   # Preserve the port's fixed Raiden palette, including mirror-match captures.
   native=rgba[:,:,:3].copy()
   for index in range(16):rgba[:,:,:3][np.all(native==v.colors[16+index],axis=2)]=palette[index]
   rgba=rgba.astype(int);q=(rgba[:,:,0]*7+127)//255|((rgba[:,:,1]*7+127)//255)<<3|((rgba[:,:,2]*3+127)//255)<<6;pixels=lookup[q].astype(np.uint8);pixels[rgba[:,:,3]==0]=0
   key,(l,top,right,bottom)=tight(pixels);alias=None;descriptor=None
   for candidate,box in known.get(key,[]):
    p=old[candidate] if candidate<len(old) else new[candidate-len(old)];xx=l-64-box[0];yy=top-36-box[1]
    if xx%2 or 36+yy<0 or 36+yy+p.get('height',84)>124 or 64+xx<0 or 64+xx+p['width']>160:continue
    alias=candidate;descriptor=dict(width=p['width'],height=p.get('height',84),x_offset=xx,y_offset=yy,image_alias=candidate);break
   if descriptor is None:
    left=l&~1;right=(right+1)&~1;pic=pixels[top:bottom,left:right];descriptor=dict(width=right-left,height=bottom-top,x_offset=left-64,y_offset=top-36,payload=encode(pic).hex())
   same=next((pid for pid,p in enumerate(old+new) if p['fighter']=='raiden' and p.get('width')==descriptor['width'] and p.get('height',84)==descriptor['height'] and p.get('x_offset',0)==descriptor['x_offset'] and p.get('y_offset',0)==descriptor['y_offset'] and ((alias is not None and (pid==alias or p.get('image_alias')==alias)) or ('payload' in descriptor and p.get('payload')==descriptor['payload']))),None)
   if same is not None:pid=same
   else:
    pid=len(old)+len(new);descriptor.update(fighter='raiden',action='native-torpedo-hit-recoil',frame=t);new.append(descriptor)
    if alias is None:key,box=tight(pic);known.setdefault(key,[]).append((pid,box))
   mirror=np.zeros_like(pixels);mirror[:,16:]=pixels[:,::-1][:,:144];hashes.append([hashlib.sha256(a.tobytes()).hexdigest() for a in (pixels,mirror)])
   height=max(0,((row['attacker_floor']-signed(row['attacker_y']))*65536-row['attacker_yf'])*4//(7*65536));delta=0 if t==c['recoil'] else (world(row)-world(trace[t-1]))//8192;assert -128<=delta<=127 and height<256;steps.append([pid,height,delta])
  cases.append(dict(fighter=name,lethal=lethal,source_folder=c['folder'],start=c['recoil'],ready=c['attacker_ready'],steps=steps,field_pixel_sha256=hashes,native_rgba_sha256=raw_hashes));print(name,lethal,'fields',len(steps),'height',max(s[1] for s in steps),'backward_q4',sum(s[2] for s in steps),flush=True)
report=dict(source_sha256=EXPECTED,base_pose_count=len(old),poses=new,cases=cases,palette_normalization='Source sprite palette indices mapped to the existing canonical Raiden palette; no alternate costume change during a move',root_convention='Preceding sprite-emission actor root minus camera AB9A/AB9E; first forward delta already supplied by carry')
(O/('native-torpedo-hit-recoil-partial-art.json' if PARTIAL else 'native-torpedo-hit-recoil-art.json')).write_text(json.dumps(report,indent=2));print('New',len(new),'payloads',sum('payload' in p for p in new),'bytes',sum(len(bytes.fromhex(p.get('payload',''))) for p in new),'timeline_bytes',sum(4*len(c['steps']) for c in cases))
