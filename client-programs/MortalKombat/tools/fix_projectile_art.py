"""Replace placeholder shots with isolated native moving sprites, in place."""
import json
from pathlib import Path
import numpy as np
from PIL import Image
from megadrive_graphics import VDP
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
m=json.loads((O/'assets.json').read_text());blob=bytearray((O/'MK.DAT').read_bytes());pal=np.array(list(blob[:16]))
def rgb(a):return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*85),-1)
colors=rgb(pal);lookup=((rgb(np.arange(256))[:,None]-colors[1:])**2).sum(2).argmin(1)+1
for f,name in [(2,'sub-zero'),(5,'liu-kang'),(6,'scorpion')]:
 frames=[];seen=set()
 for t in range(55,73):
  v=VDP(R/f'build/dynamics-{name}-shot-far/{t:03}.vdp')
  sprites=[s for s in v.sprites() if s['palette']==0 and s['y']>32 and ((s['attr']&2047)<0xad if f==6 else (s['attr']&2047)<0x35 if f==5 else (s['attr']&2047)>=0xcd)]
  im=v.sprite_canvas(sprites);box=im.getbbox()
  if not box:continue
  l,y,r,b=box
  if f==6:l=max(l,r-64)
  im=im.crop((l,y,r,b));im=im.resize((min(32,(im.width+1)//2),min(16,round(im.height*4/7))),Image.Resampling.NEAREST)
  canvas=Image.new('RGBA',(32,16));canvas.alpha_composite(im,((32-im.width)//2,(16-im.height)//2))
  a=np.asarray(canvas).astype(int);q=(a[:,:,0]*7+127)//255|((a[:,:,1]*7+127)//255)<<3|((a[:,:,2]*3+127)//255)<<6
  pixels=lookup[q].astype(np.uint8);pixels[a[:,:,3]==0]=0
  if pixels.tobytes() in seen:continue
  seen.add(pixels.tobytes());frames.append(pixels)
  if len(frames)==2:break
 assert frames
 if len(frames)==1:frames*=2
 data=bytearray()
 for flip in (False,True):
  for pixels in frames:
   p=pixels[:,::-1] if flip else pixels;data.extend(((p[:,::2]<<4)|p[:,1::2]).tobytes())
 off=m['shot_offsets'][f];blob[off:off+1024]=data
 Image.fromarray(colors[frames[0]].astype(np.uint8)).resize((320,160),Image.Resampling.NEAREST).save(O/f'{name}-shot.png')
(O/'MK.DAT').write_bytes(blob)
