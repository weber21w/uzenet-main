"""Prepare Sonya's landed square wave and paired leg grab from native fields.

Development-time extraction. The build consumes only native-sonya-moves-art.json,
so a rebuild needs neither the emulator nor the VDP captures.
"""
import hashlib,json
from pathlib import Path
import numpy as np
from PIL import Image
from megadrive_graphics import VDP
from pack_native_sweeps import encode
from capture_reference import EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';B=O/'damage-queues-opt/baseline'
FIELDS=128  # ages stored for each paired leg grab
m=json.loads((B/'assets.json').read_text());blob=(B/'MK.DAT').read_bytes();poses=m['poses']+m['combat_poses'];known={}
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
 known.setdefault((w,h,data[off:off+w*h//2]),[]).append(pid)
prepared=json.loads((O/'native-sonya-wave-art-prepared.json').read_text());assert prepared['base_pose_count']==len(poses)==1838
new=[dict(p) for p in prepared['poses']]
every=lambda pid:poses[pid] if pid<len(poses) else new[pid-len(poses)]
def original(pid):
 while 'image_alias' in every(pid):pid=every(pid)['image_alias']
 return pid
for i,p in enumerate(new):
 source=original(len(poses)+i)
 if 'image_alias' in p:p['image_alias']=source
 if source>=len(poses):
  raw=bytes.fromhex(every(source)['payload'])
known.setdefault((p['width'],p['height'],raw[:p['width']*p['height']//2]),[source]).append(len(poses)+i)
s16=lambda v:v-65536 if v>=32768 else v
def quantize(image):
 rgba=np.asarray(image.resize((160,124),Image.Resampling.NEAREST)).astype(int)
 q=(rgba[:,:,0]*7+127)//255|((rgba[:,:,1]*7+127)//255)<<3|((rgba[:,:,2]*3+127)//255)<<6
 pixels=lookup[q].astype(np.uint8);pixels[rgba[:,:,3]==0]=0;return pixels
def trim(pixels):
 ys,xs=np.nonzero(pixels);l=int(xs.min())&~1;r=(int(xs.max())+2)&~1;t=int(ys.min());b=int(ys.max())+1
 return l,t,r-l,b-t,encode(pixels[t:b,l:r])
def add(pixels,action,frame):
 l,t,w,h,payload=trim(pixels);same=known.setdefault((w,h,payload[:w*h//2]),[])
 for pid in same:
  if (every(pid)['x_offset'],every(pid).get('y_offset',0))==(l-64,t-36):return pid
 p=dict(width=w,height=h,x_offset=l-64,y_offset=t-36,fighter='sonya',action=action,frame=frame)
 if same:p['image_alias']=same[0]
 else:p['payload']=payload.hex()
 new.append(p);same.append(len(poses)+len(new)-1);return same[-1]
def ram(folder,t):
 raw=np.frombuffer((R/'build'/folder/f'{t:06}.wram').read_bytes(),'<u2');return lambda a:int(raw[a//2])
def root(folder,t,base):
 """World-independent actor root used by the sprites displayed at field t."""
 w=ram(folder,t-1);y=s16(w(base+4));floor=w(0xcafe if base==0xcb48 else 0xcbfe)
 return w(base)-s16(w(0xab9a)),y,floor,s16(w(0xab9e))
def drawing(folder,t,base,costume=None):
 x,y,floor,cam=root(folder,t,base);v=VDP(R/'build'/folder/f'{t:06}.vdp')
 if costume is not None:v.colors[16:32]=costume
 rise=max(0,floor-y);image=Image.new('RGBA',(768,384));palette=0 if base==0xcb48 else 1
 if palette and floor<y:rise=0
 for s in reversed(v.sprites()):
  if s['palette']==palette and s['w']>=16 and s['y']>20:image.alpha_composite(s['image'],(s['x']+224,s['y']+rise+cam-16+64))
 left=x-40+96;pixels=quantize(image.crop((left,63,left+320,280)))
 if palette:
  # Victims face their attacker; store them facing right like every record.
  out=np.zeros_like(pixels);out[:,16:]=pixels[:,::-1][:,:144];pixels=out
 return pixels
def height(y,floor):return max(0,round((floor-y)*4/7))

# Landed square wave: row zero is the native contact field.
r=json.loads((O/'native-sonya-wave-art-reference.json').read_text());assert r['source_sha256']==EXPECTED
case=next(c for c in r['cases'] if c['target_jump'] is not None);t0=case['contact'];trace=case['trace'];folder=case['folder'];recoil=[];q4=0.0
world=lambda q:s16(q['camera'])+q['x']+q['xf']/65536
for t in range(t0,case['ready']):
 row=trace[t];dx=round((world(row)-world(trace[t0]))*8)-q4;q4+=dx
 recoil.append([add(drawing(folder,t,0xcb48),'native-sonya-wave-landed',t),height(s16(row['y']),row['floor_y']),int(dx)])
# Victim flight: native roots relative to contact, continued with its own gravity.
reference=json.loads((O/'native-sonya-wave-reference.json').read_text());flights={}
for c in reference['cases']:
 if c['contact'] is None or c['initial_hp']!=1:continue
 t=c['trace'];k=c['contact'];ys=[q['target_y']-t[k]['target_y'] for q in t[k:k+60]]
 last=next(i for i in range(5,60) if t[k+i]['target_x']==t[k+i-1]['target_x']);flights.setdefault(tuple(ys[:last]),0);flights[tuple(ys[:last])]+=1
longest=max(flights,key=len)
agree=sum(n for f,n in flights.items() if all(abs(a-b)<=1 for a,b in zip(f,longest)))
print('wave flights',len(flights),'longest',len(longest),longest,'agreeing',agree,sum(flights.values()))

# Paired leg grab against every victim.
r=json.loads((O/'native-sonya-leggrab-art-reference.json').read_text());assert r['source_sha256']==EXPECTED
costumes=[VDP(R/f'build/strikes-{name}/002120.vdp').colors[:16].copy() for name in m['fighters']]
grabs=[];previews=[]
for c in r['cases']:
 if c['folder'] is None:continue
 for f in c['frames']:assert hashlib.sha256((R/'build'/c['folder']/f'{f["field"]:06}.vdp').read_bytes()).hexdigest()==f['vdp_sha256']
 v=c['victim'];folder=c['folder'];g=c['grab'];trace=c['trace'];seen={};art=[];seq=[];rows=[]
 free=next(t for t in range(g+60,160) if trace[t]['target_action']==0x303)-g
 up=next(t for t in range(g+60,160) if trace[t]['target_action']==0x30a)-g
 drain=c['contact']-g;recovery=c['ready']-g
 for age in range(FIELDS):
  t=min(g+age,159);row=trace[t];attacker=0
  if age<recovery:attacker=add(drawing(folder,t,0xcb48),'native-leg-grab',age)
  if age<free:
   pixels=drawing(folder,t,0xcc48,costumes[v]);key=pixels.tobytes()
   if key not in seen:
    l,top,w,h,payload=trim(pixels);assert 2<=38+top-36 and 38+top-36+h<=126
    seen[key]=len(art);art.append(dict(width=w,height=h,x_offset=l-64,y_offset=top-36,payload=payload.hex(),age=age));previews.append(pixels)
   seq.append(seen[key])
  else:seq.append(seq[-1])
  shown=trace[t-1];w=ram(folder,t-1);y=s16(shown['target_y'])
  rows.append([attacker,round((shown['target_x']+shown['target_xf']/65536-shown['x']-shown['xf']/65536)/2),height(y,w(0xcbfe)),30 if age>=drain else 0])
 grabs.append(dict(victim=v,recovery=recovery,free=free,rise=up,drain=drain,rows=rows,sequence=seq,poses=art))
 print(m['fighters'][v],'recovery',recovery,'free',free,'rise',up,'drain',drain,'victim drawings',len(art),'bytes',sum(len(p['payload'])//2 for p in art),'max',max(x[2] for x in rows),min(x[1] for x in rows))
report=dict(source_sha256=EXPECTED,base_pose_count=len(poses),poses=new,wave_miss=prepared['steps'],wave_recoil=recoil,wave_flight=list(longest),grabs=grabs)
(O/'native-sonya-moves-art.json').write_text(json.dumps(report))
print('poses',len(new),'payload bytes',sum(len(p.get('payload',''))//2 for p in new),'recoil',len(recoil),recoil)
