"""Extract root-normalized native throw victims, including held/rotated poses."""
import hashlib,json,struct
from pathlib import Path
import numpy as np
from PIL import Image
from megadrive_graphics import VDP
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
m=json.loads((O/'assets.json').read_text());pal=np.frombuffer((O/'MK.DAT').read_bytes()[:16],np.uint8).astype(int)
def rgb(a):return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*85),axis=-1)
colors=rgb(pal);lookup=((rgb(np.arange(256))[:,None]-colors[1:])**2).sum(axis=2).argmin(axis=1)+1
blob=bytearray();known={};poses=[];pairs=[];previews=[];aligned=[]
costumes=[VDP(R/f'build/strikes-{name}/002120.vdp').colors[:16].copy() for name in m['fighters']]
def pack(a):return ((a[:,::2]<<4)|a[:,1::2]).tobytes()
for attacker in range(7):
 group=[];aligned_group=[]
 trace=json.loads((O/f'dynamics-{m["fighters"][attacker]}.json').read_text())['throw']['trace'][12:116]
 for victim in range(7):
  seq=[];cached={};folder=R/f'build/throw-pair-{attacker}-{victim}'
  # Independent captures can enter the throw on different scheduler fields.
  # Match the established runtime trajectory using native attacker pose/state,
  # victim action/health, and camera-independent root separation/height.
  native=[]
  for field in range(2119,2236):
   w=np.frombuffer((folder/f'{field:06}.wram').read_bytes(),'<u2')
   native.append([int(w[o//2]) for o in (0xcab4,0xcaf6,0xcbb4,0xcbf6,0xcbb6,0xcb48,0xcb4a,0xcb4c,0xcb4e,0xcc48,0xcc4a,0xcc4c,0xcc4e)])
  def position(r):return (r[9]+r[10]/65536-r[5]-r[6]/65536,r[11]+r[12]/65536)
  fields=[];previous=0
  for tick,target in enumerate(trace):
   tx,ty=position(target)
   def score(j):
    r=native[j];rx,ry=position(r)
    return 10000*sum(r[k]!=target[k] for k in (0,1,2))+1000*abs(r[4]-target[4])+4*((rx-tx)**2+(ry-ty)**2)+abs(j-tick-1)
   previous=min(range(previous,len(native)),key=score);fields.append(2119+previous)
  aligned_group.append(fields)
  for tick in range(104):
   frame=fields[tick];p=folder/f'{frame:06}.vdp';ram=np.frombuffer(p.with_suffix('.wram').read_bytes(),'<u2')
   pose=int(ram[0xcbf6//2])
   v=VDP(p);sprites=[s for s in v.sprites() if s['palette']==1 and s['y']>20 and s['w']>=16]
   assert sprites,(attacker,victim,tick)
   # Script pointers can lead displayed tile uploads; only reuse identical capture fields.
   key=frame
   if key not in cached:
    root=int(ram[0xcc48//2])+int(ram[0xcc4a//2]>=32768)
    yy=int(ram[0xcc4c//2]);yy=yy-65536 if yy>=32768 else yy
    dy=104-yy-int(ram[0xcc4e//2]>=32768)
    hs=int(v.words[((v.r[13]&63)*1024+400)//2]);hs=hs-65536 if hs>=32768 else hs
    x=root+hs-384;canvas=Image.new('RGBA',(768,384))
    # Normalize the opponent's palette to their ordinary P1 costume.
    v.colors[16:32]=costumes[victim]
    sprites=[s for s in v.sprites() if s['palette']==1 and s['y']>20 and s['w']>=16]
    for s in reversed(sprites):canvas.alpha_composite(s['image'],(s['x']+224,s['y']+dy+64))
    a=np.asarray(canvas.crop((x+96,63,x+416,280)).resize((160,124),Image.Resampling.NEAREST)).astype(int)
    q=(a[:,:,0]*7+127)//255|((a[:,:,1]*7+127)//255)<<3|((a[:,:,2]*3+127)//255)<<6
    pixels=lookup[q].astype(np.uint8);pixels[a[:,:,3]==0]=0
    # Mirror about the fighter's 48px anchor, centered at x=88 in the canvas.
    canonical=np.zeros_like(pixels);canonical[:,16:]=pixels[:,::-1][:,:144]
    digest=canonical.tobytes()
    if digest not in known:
     ys,xs=np.where(canonical!=0);assert len(xs)
     lo=int(xs.min())&~1;hi=(int(xs.max())+2)&~1;top=int(ys.min());bottom=int(ys.max())+1
     trim=canonical[top:bottom,lo:hi];offset=len(blob);height,width=trim.shape
     for view in (trim,trim[:,::-1]):blob.extend(pack(view))
     for view in (trim,trim[:,::-1]):
      for row in view:
       cols=np.flatnonzero(row);blob.extend((int(cols[0])&~1,(int(cols[-1])+2)&~1) if len(cols) else (0,0))
     known[digest]=len(poses);poses.append(dict(offset=offset,width=width,height=height,x_offset=lo-64,y_offset=top-36,victim=victim,source=str(p.relative_to(R)),native_pose=pose,sha256=hashlib.sha256(digest).hexdigest()))
     previews.append(canonical)
    cached[key]=known[digest]
   seq.append(cached[key])
  group.append(seq)
 pairs.append(group);aligned.append(aligned_group);print('victims for attacker',attacker,'unique',len(poses),'bytes',len(blob),flush=True)
(O/'THROW_VICTIMS.DAT').write_bytes(blob)
(O/'throw-victims.json').write_text(json.dumps(dict(poses=poses,pairs=pairs,aligned_source_fields=aligned,bytes=len(blob),scale=[.5,4/7],source='49 native six-button matchup captures; pose/root-aligned to runtime throw traces; P2 palette normalized to ordinary P1 costume'),indent=2))
sheet=Image.new('RGB',(160*7,124*7))
for a in range(7):
 for v in range(7):sheet.paste(Image.fromarray(colors[previews[pairs[a][v][24]]].astype(np.uint8)),(v*160,a*124))
sheet.save(O/'throw-victims-preview.png')
