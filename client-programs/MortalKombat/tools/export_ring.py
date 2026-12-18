"""Replace Sonya's authored ring and cast with native displayed tiles."""
import json,re,struct
from pathlib import Path
import numpy as np
from PIL import Image
from megadrive_graphics import VDP
R=Path(__file__).resolve().parents[1];O=R/'build/actors';m=json.loads((O/'assets.json').read_text());blob=bytearray((O/'MK.DAT').read_bytes())
reference=json.loads((O/'ring-reference.json').read_text());miss=next(r for r in reference if r['mode']=='miss');tr=miss['trace']
assert tr[38][6:8]==[6,16384] and next(t-20 for t in range(21,180) if tr[t][0]==0xb7ac)==58
assert next(r for r in reference if r['mode']=='hit')['damage']==19
assert next(r for r in reference if r['mode']=='block')['damage']==5
assert next(r for r in reference if r['mode']=='chip-ko')['damage']==1
pal=np.frombuffer(bytes(blob[:16]),np.uint8).astype(int)
def rgb(a):return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*85),axis=-1)
colors=rgb(pal);lookup=((rgb(np.arange(256))[:,None]-colors[1:])**2).sum(axis=2).argmin(axis=1)+1
def indices(im):
 a=np.asarray(im).astype(int);q=(a[:,:,0]*7+127)//255|((a[:,:,1]*7+127)//255)<<3|((a[:,:,2]*3+127)//255)<<6
 p=lookup[q].astype(np.uint8);p[a[:,:,3]==0]=0;return p
def pack(a):return ((a[:,::2]<<4)|a[:,1::2]).tobytes()
base=m.get('ring_base_pose_count',len(m['combat_poses']));m['combat_poses']=m['combat_poses'][:base]
cursor=8000;known={};sequence=[];images=[]
for t in range(20,78):
 path=R/f'build/ring-miss/{t:03}.vdp';v=VDP(path);w=np.frombuffer(path.with_suffix('.wram').read_bytes(),'<u2')
 root=int(w[0xcb48//2])+int(w[0xcb4a//2]>=32768);hs=int(v.words[((v.r[13]&63)*1024+400)//2]);hs=hs-65536 if hs>=32768 else hs;x=root+hs-384
 sprites=[s for s in v.sprites() if s['palette']==0 and s['y']>20 and (s['attr']&2047)<0xb9]
 canvas=Image.new('RGBA',(768,256))
 for sp in reversed(sprites):canvas.alpha_composite(sp['image'],(sp['x']+224,sp['y']))
 pixels=indices(canvas.crop((x+96,-1,x+416,216)).resize((160,124),Image.Resampling.NEAREST));key=pixels.tobytes()
 if key not in known:
  ys,xs=np.where(pixels!=0);lo=int(xs.min())&~1;hi=(int(xs.max())+2)&~1;top=int(ys.min());bottom=int(ys.max())+1;trim=pixels[top:bottom,lo:hi];height,width=trim.shape;data=bytearray()
  for view in (trim,trim[:,::-1]):data.extend(pack(view))
  for view in (trim,trim[:,::-1]):
   for row in view:
    cols=np.flatnonzero(row);data.extend((int(cols[0])&~1,(int(cols[-1])+2)&~1) if len(cols) else (0,0))
  p=dict(offset=cursor,width=width,x_offset=lo-64,height=height,y_offset=top-36,fighter='sonya',action='native-ring',frame=t)
  assert cursor+len(data)<=30976,('ring region full',cursor,len(data))
  blob[cursor:cursor+len(data)]=data;cursor+=len(data);ident=len(m['poses'])+len(m['combat_poses']);m['combat_poses'].append(p)
  struct.pack_into('<IBbBb',blob,m['throw_directory']+(ident-len(m['poses']))*8,p['offset'],width,p['x_offset'],height,p['y_offset']);known[key]=ident;images.append(Image.fromarray(colors[pixels].astype(np.uint8)))
 ident=known[key]
 if sequence and sequence[-1][0]==ident:sequence[-1][1]+=1
 else:sequence.append([ident,1])
assert m['throw_directory']+len(m['combat_poses'])*8<=966296
m['mechanics_sequences'][3][6]=sequence;m['ring_base_pose_count']=base
for record in m['mechanics_captures']:
 if record['fighter']=='sonya' and record['action']=='projectile':record.update(ticks=58,steps=len(sequence),source='ring-miss')
flat=[];offsets=[];lengths=[]
for group in m['mechanics_sequences']:
 offsets.append([]);lengths.append([])
 for seq in group:offsets[-1].append(len(flat));lengths[-1].append(len(seq));flat.extend(seq)
encoded=b''.join(struct.pack('<HB',*s) for s in flat);assert 1536+len(encoded)<=4096;blob[1536:1536+len(encoded)]=encoded
h=O/'mechanics_assets.h';s=h.read_text()
for key,kind,data in [('offsets','u16',offsets),('lengths','u8',lengths)]:
 s=re.sub(r'static const '+kind+r' mk_mechanics_'+key+r'\[7\]\[9\] PROGMEM=\{.*?\};','static const '+kind+' mk_mechanics_'+key+'[7][9] PROGMEM={'+','.join('{'+','.join(map(str,r))+'}' for r in data)+'};',s)
h.write_text(s)
# Visible ring pixels, scaled on the same 1/2 x 4/7 grid as the actors.
v=VDP(R/'build/ring-miss/040.vdp');im=v.sprite_canvas([s for s in v.sprites() if s['palette']==0 and (s['attr']&2047)>=0xb9]);box=im.getbbox();assert round((((box[1]+box[3])/2+1)*4/7)+2-8)==70,'native ring vertical anchor';im=im.crop(box);im=im.resize(((im.width+1)//2,round(im.height*4/7)),Image.Resampling.NEAREST)
assert im.width<=32 and im.height<=16
canvas=Image.new('RGBA',(32,16));canvas.alpha_composite(im,((32-im.width)//2,(16-im.height)//2));ix=indices(canvas)
blob[m['shot_offsets'][3]:m['shot_offsets'][3]+1024]=b''.join(pack(ix[:,::-1] if flip else ix) for flip in (False,True) for phase in range(2))
Image.fromarray(colors[ix].astype(np.uint8)).resize((256,128),Image.Resampling.NEAREST).save(O/'sonya-shot.png')
sheet=Image.new('RGB',(160*len(images),124))
for i,im in enumerate(images):sheet.paste(im,(160*i,0))
sheet.save(O/'native-ring-cast.png')
(O/'MK.DAT').write_bytes(blob);(O/'assets.json').write_text(json.dumps(m,indent=2))
p=O/'special-reference.json';d=json.loads(p.read_text());d['cast_recovery'][3]=58;d['shot_damage'][3]=19;d['remaining']=[x for x in d['remaining'] if 'Sonya ring' not in x];p.write_text(json.dumps(d,indent=2))
h=O/'special_reference.h';s=h.read_text()
for name,key in [('cast_recovery','cast_recovery'),('shot_damage','shot_damage')]:s=re.sub(r'mk_native_'+name+r'\[7\] PROGMEM=\{.*?\};','mk_native_'+name+'[7] PROGMEM={'+','.join(map(str,d[key]))+'};',s)
h.write_text(s)
p=O/'dynamics-reference.json';d=json.loads(p.read_text());d['rows'][3][:3]=[50,18,3];d['remaining']=[x.replace('Sonya ring command not yet recovered; slide contact motion remains approximate','Slide contact motion and global special cadence remain approximate') for x in d['remaining']];p.write_text(json.dumps(d,indent=2));h=O/'dynamics_assets.h';s=h.read_text();s=re.sub(r'mk_special_motion\[7\]\[6\] PROGMEM=\{.*?\};','mk_special_motion[7][6] PROGMEM={'+','.join('{'+','.join(map(str,r))+'}' for r in d['rows'])+'};',s);h.write_text(s)
print('ring poses',len(images),'bytes',cursor-8000,'sequence',sequence)

