"""Replace the unverified crouch-kick slide placeholders with measured native art."""
import json,re,struct
from pathlib import Path
import numpy as np
from PIL import Image
from megadrive_graphics import VDP
R=Path(__file__).resolve().parents[1];O=R/'build/actors';m=json.loads((O/'assets.json').read_text());blob=bytearray((O/'MK.DAT').read_bytes())
reference=json.loads((O/'slide-reference.json').read_text());miss=next(r for r in reference if r['gap']==400);tr=miss['trace']
assert miss['damage']==0 and next(t-12 for t in range(13,160) if tr[t][0]==0xb7ac)==59
assert tr[12][4:6]==[6,0] and next(t-12 for t in range(13,160) if tr[t][4]==0)==37
assert all(r['damage']==10 for r in reference if r['gap']!=400)
for case in json.loads((O/'slide-block-reference.json').read_text()):
 trace=case['trace'];contact=next(i for i,r in enumerate(trace) if r[3]<120);ready=next(i for i in range(13,160) if trace[i][0]==0xb7ac)
 assert case['damage']==3 and ready-contact==19
pal=np.frombuffer(bytes(blob[:16]),np.uint8).astype(int)
def rgb(a):return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*85),axis=-1)
colors=rgb(pal);lookup=((rgb(np.arange(256))[:,None]-colors[1:])**2).sum(axis=2).argmin(axis=1)+1
cursor=4096
# These two IDs belong exclusively to the old Sub-Zero rush sequence.
ids=m.get('slide_pose_ids',[m['mechanics_sequences'][2][7][2][0],m['mechanics_sequences'][2][7][3][0]])
assert m['throw_directory']+len(m['combat_poses'])*8<=966296,'throw export has used secondary reclaimed region'
for ident,t in zip(ids,(20,23)):
 path=R/f'build/slide-400/{t:03}.vdp';v=VDP(path);w=np.frombuffer(path.with_suffix('.wram').read_bytes(),'<u2')
 root=int(w[0xcb48//2])+int(w[0xcb4a//2]>=32768)
 hs=int(v.words[((v.r[13]&63)*1024+400)//2]);hs=hs-65536 if hs>=32768 else hs;x=root+hs-384
 canvas=Image.new('RGBA',(768,256))
 for sp in reversed([s for s in v.sprites() if s['palette']==0 and s['w']>=16 and s['y']>20 and x-48<=s['x']<x+112]):canvas.alpha_composite(sp['image'],(sp['x']+224,sp['y']))
 a=np.asarray(canvas.crop((x+96,-1,x+416,216)).resize((160,124),Image.Resampling.NEAREST)).astype(int)
 q=(a[:,:,0]*7+127)//255|((a[:,:,1]*7+127)//255)<<3|((a[:,:,2]*3+127)//255)<<6
 pixels=lookup[q].astype(np.uint8);pixels[a[:,:,3]==0]=0
 ys,xs=np.where(pixels!=0);lo=int(xs.min())&~1;hi=(int(xs.max())+2)&~1;top=int(ys.min());bottom=int(ys.max())+1
 trim=pixels[top:bottom,lo:hi];height,width=trim.shape;data=bytearray()
 for view in (trim,trim[:,::-1]):data.extend(((view[:,::2]<<4)|view[:,1::2]).tobytes())
 for view in (trim,trim[:,::-1]):
  for row in view:
   cols=np.flatnonzero(row);data.extend((int(cols[0])&~1,(int(cols[-1])+2)&~1) if len(cols) else (0,0))
 if t==23:assert height<40 and width>=32,'slide hold must use the displayed low-profile sprite, not the leading animation pointer'
 p=dict(offset=cursor,width=width,x_offset=lo-64,height=height,y_offset=top-36,fighter='sub-zero',action='native-slide',frame=t)
 assert cursor+len(data)<=30976
 blob[cursor:cursor+len(data)]=data;cursor+=len(data);m['combat_poses'][ident-len(m['poses'])]=p
 struct.pack_into('<IBbBb',blob,m['throw_directory']+(ident-len(m['poses']))*8,p['offset'],width,p['x_offset'],height,p['y_offset'])
# Keep the existing offsets/lengths of every other mechanics sequence unchanged.
sequence=[[m['mechanics_sequences'][2][7][0][0],1],[ids[0],5]]+[[ids[1],6]]*7+[[ids[1],7],[ids[0],4]]
assert len(sequence)==11 and sum(t for p,t in sequence)==59
m['mechanics_sequences'][2][7]=sequence;m['slide_pose_ids']=ids
flat=[step for group in m['mechanics_sequences'] for seq in group for step in seq]
encoded=b''.join(struct.pack('<HB',*step) for step in flat);blob[1536:1536+len(encoded)]=encoded
(O/'MK.DAT').write_bytes(blob);(O/'assets.json').write_text(json.dumps(m,indent=2))
(O/'slide_assets.h').write_text(f'#define MK_SLIDE_START {ids[0]}\n#define MK_SLIDE_HOLD {ids[1]}\n')
p=O/'dynamics-reference.json';d=json.loads(p.read_text());d['rows'][2][3:]=[48,0,37];d['remaining']=[x.replace('Sub-Zero slide and Sonya ring commands not yet recovered','Sonya ring command not yet recovered; slide contact motion remains approximate') for x in d['remaining']];p.write_text(json.dumps(d,indent=2))
h=O/'dynamics_assets.h';s=h.read_text();s=re.sub(r'mk_special_motion\[7\]\[6\] PROGMEM=\{.*?\};','mk_special_motion[7][6] PROGMEM={'+','.join('{'+','.join(map(str,r))+'}' for r in d['rows'])+'};',s);h.write_text(s)
p=O/'special-reference.json';d=json.loads(p.read_text());d['rush_damage'][2]=10;p.write_text(json.dumps(d,indent=2))
h=O/'special_reference.h';s=h.read_text();s=re.sub(r'mk_native_rush_damage\[7\] PROGMEM=\{.*?\};','mk_native_rush_damage[7] PROGMEM={'+','.join(map(str,d['rush_damage']))+'};',s);h.write_text(s)
print('native slide',ids,'reclaimed bytes',cursor-4096)
