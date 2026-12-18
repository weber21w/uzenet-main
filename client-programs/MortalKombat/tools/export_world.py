"""Seven native wide arenas, separate scroll planes and compact tile/NPC animation."""
import json,re
from pathlib import Path
import numpy as np
from PIL import Image
from megadrive_graphics import VDP
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
meta=json.loads((O/'assets.json').read_text());palette=np.frombuffer((O/'MK.DAT').read_bytes()[:16],np.uint8).astype(int)
def rgb(a):return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*85),axis=-1)
colors=rgb(palette);lookup=((rgb(np.arange(256))[:,None]-colors[1:])**2).sum(axis=2).argmin(axis=1)+1
def indices(a):
 a=np.asarray(a).astype(int);q=(a[:,:,0]*7+127)//255|((a[:,:,1]*7+127)//255)<<3|((a[:,:,2]*3+127)//255)<<6
 out=lookup[q].astype(np.uint8)
 if a.shape[2]==4:out[a[:,:,3]==0]=0
 return out
def pack(a):return ((a[:,::2]<<4)|a[:,1::2]).tobytes()
names=['courtyard','goros-lair','the-pit','palace-gates','warrior-shrine','throne-room','pit-bottom'];ids=[0,5,3,1,2,4,6]
archive=bytearray();records=[];verified=0
for name,ident in zip(names,ids):
 paths=sorted((R/f'build/arena-{ident}').glob('*.vdp'));assert len(paths)==32
 ref=VDP(paths[0]);hbase=(ref.r[13]&63)*512;frames=[[],[]]
 for path in paths:
  v=VDP(path);v.words=v.words.copy();b=(v.r[13]&63)*512;v.words[b:b+448]=ref.words[hbase:hbase+448];v.vs=ref.vs
  planes=[]
  for layer in (1,0):
   a,p=v.plane(layer);rows=[];prs=[]
   for y in range(224):
    mode=v.r[11]&3;sy=y if mode==3 else y&~7 if mode==2 else 0
    hs=int(v.words[((v.r[13]&63)*1024+sy*4+layer*2)//2])&1023;xx=(np.arange(512)-96-hs)%a.shape[1]
    vi=((np.arange(512)-96)//16*2+layer)%40 if v.r[11]&4 else layer;yy=(y+v.vs[vi])%a.shape[0]
    rows.append(a[yy,xx]);prs.append(p[yy,xx])
   planes.append((np.array(rows),np.array(prs)))
  (bb,bp),(aa,ap)=planes;bi=np.where(bb%16,bb,v.r[7]&63);mask=(aa%16!=0)&(~bp|ap|(bb%16==0))
  far=v.colors[bi].copy();near=v.colors[aa].copy()
  if v.r[12]&8:
   low=~(ap|bp);far[low]=v.shadow[bi[low]];near[low]=v.shadow[aa[low]]
  combined=np.where(mask[:,:,None],near,far)
  assert np.array_equal(combined[:,96:416],np.asarray(v.background())),(name,path,'native plane composition')
  verified+=320*224
  rgba=np.zeros((224,512,4),np.uint8);rgba[:,:,:3]=near;rgba[:,:,3]=mask*255;front=Image.fromarray(rgba)
  for sprite in reversed(v.sprites()):
   if sprite['palette']==2 and sprite['y']>=35:front.alpha_composite(sprite['image'],(sprite['x']+96,sprite['y']))
  frames[0].append(indices(Image.fromarray(far).resize((256,128),Image.Resampling.NEAREST)))
  frames[1].append(indices(front.resize((256,128),Image.Resampling.NEAREST)))
 if name=='the-pit':
  # One scroll plane: clouds animate within the sky, bridge shares camera speed.
  for i in range(32):
   # The moon belongs to the stationary near plane. Do not cut it across
   # independently scrolling cloud rows in the single-plane renderer.
   frames[1][i][:78]=0
   mask=frames[1][i]!=0;frames[0][i][mask]=frames[1][i][mask];frames[1][i][:]=0
 if name=='goros-lair':
  # Keep dark, half-lit and fully lit eyes, retaining the captured blink timing.
  seq=frames[0];unique=list({a.tobytes():a for a in seq}.values())
  unique.sort(key=lambda a:int(np.asarray(a[66],dtype=int).sum()))
  choices=[unique[i] for i in (0,len(unique)//2,len(unique)-1)]
  frames[0]=[min(choices,key=lambda b:int(np.count_nonzero(a!=b))) for a in seq]
 stage=bytearray();layers=[]
 for seq in frames:
  base=len(stage);stage.extend(pack(seq[0]));changed=np.any(np.stack(seq)!=seq[0],axis=(0,2));ys=np.flatnonzero(changed)
  top=int(ys[0]) if len(ys) else 0;bottom=int(ys[-1])+1 if len(ys) else 0;unique={};order=[];anim=len(stage)
  for a in seq:
   data=pack(a[top:bottom]);
   if data not in unique:unique[data]=len(unique);stage.extend(data)
   order.append(unique[data])
  layers.append(dict(base=base,animation=anim,top=top,bottom=bottom,frame_bytes=(bottom-top)*128,sequence=order,unique=len(unique)))
 assert len(stage)<=65535,(name,len(stage),layers)
 rec=dict(name=name,native_id=ident,disk=len(archive),bytes=len(stage),layers=layers,source=str(paths[0].relative_to(R)));records.append(rec);archive.extend(stage)
 composed=frames[0][0].copy();a=frames[1][0];composed[a!=0]=a[a!=0]
 Image.fromarray(colors[composed].astype(np.uint8)).resize((768,384),Image.Resampling.NEAREST).save(O/f'world-{name}.png')
 print(name,len(stage),[(l['top'],l['bottom'],l['unique']) for l in layers],flush=True)
(O/'WORLD.DAT').write_bytes(archive)
slot=(json.loads((O/'audio.json').read_text())['end']+1023)//1024*1024
assert slot+max(r['bytes'] for r in records)<=61*65536
h=f'#define MK_WORLD_BYTES {len(archive)}UL\n#define MK_WORLD_SLOT {slot}UL\n#define MK_WORLD_STAGES 7\n'
h+='typedef struct {u16 base,animation,bytes;u8 top,bottom;} MkWorldLayer;\n'
for name,key in [('offsets','disk'),('sizes','bytes')]:h+='static const u32 mk_world_'+name+'[7] PROGMEM={'+','.join(str(r[key])+'UL' for r in records)+'};\n'
h+='static const MkWorldLayer mk_world_layers[7][2] PROGMEM={'+','.join('{'+','.join('{%d,%d,%d,%d,%d}'%(l['base'],l['animation'],l['frame_bytes'],l['top'],l['bottom']) for l in r['layers'])+'}' for r in records)+'};\n'
h+='static const u8 mk_world_sequences[7][2][32] PROGMEM={'+','.join('{'+','.join('{'+','.join(map(str,l['sequence']))+'}' for l in r['layers'])+'}' for r in records)+'};\n'
(O/'world_assets.h').write_text(h);(O/'world.json').write_text(json.dumps(dict(bytes=len(archive),slot=slot,stages=records,verified_native_pixels=verified,width=256,height=128,initial_camera=48),indent=2))
