"""Pack original paired fatality sprites; keep only the active clip in SPI RAM."""
import hashlib,json,struct,sys
from pathlib import Path
import numpy as np
from PIL import Image
from megadrive_graphics import VDP
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
def pack_pair(folder,pit=False,reptile=()):
 out=folder/'clip.bin'
 if out.exists() and (folder/'clip.json').exists():return
 capture=json.loads((folder/'capture.json').read_text());frames=capture['frames'];assert len(frames)==100
 pal=np.frombuffer((O/'MK.DAT').read_bytes()[:16],np.uint8).astype(int)
 if reptile:pal[14]=56
 def rgb(a):return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*85),axis=-1)
 colors=rgb(pal);lookup=((rgb(np.arange(256))[:,None]-colors[1:])**2).sum(2).argmin(1)+1
 blob=bytearray(len(frames)*8);known={};hashes=[];previews=[]
 for k,record in enumerate(frames):
  p=folder/record['file'];v=VDP(p.with_suffix('.vdp'))
  for player in reptile:
   for index,shade in [(2,9),(5,14),(7,14),(8,14),(9,13),(11,13),(14,9)]:
    v.colors[player*16+index]=colors[shade]
  sprites=[s for s in v.sprites() if (s['palette'] in (0,1) and s['w']>=16) or (s['palette']==2 and s['y']>=80)]
  im=v.sprite_canvas(sprites)
  if pit:
   im=v.background().convert('RGBA');im.alpha_composite(v.sprite_canvas([s for s in sprites if s['palette']!=0]))
  im=im.resize((160,128),Image.Resampling.NEAREST);a=np.asarray(im).astype(int)
  q=(a[:,:,0]*7+127)//255|((a[:,:,1]*7+127)//255)<<3|((a[:,:,2]*3+127)//255)<<6
  ix=lookup[q].astype(np.uint8);ix[a[:,:,3]==0]=0
  if not pit:ix[:10]=0
  ys,xs=np.nonzero(ix);assert len(xs),(folder,k,'no sprites')
  x=int(xs.min())&~1;y=int(ys.min());w=(int(xs.max())+2&~1)-x;h=int(ys.max())+1-y
  crop=ix[y:y+h,x:x+w];key=(w,h,crop.tobytes())
  if key not in known:
   known[key]=len(blob)
   for pixels in ((crop,) if pit else (crop,crop[:,::-1])):blob.extend(((pixels[:,::2]<<4)|pixels[:,1::2]).tobytes())
  struct.pack_into('<IBBBB',blob,k*8,known[key],x,y,w,h)
  hashes.append(hashlib.sha256(p.with_suffix('.vdp').read_bytes()).hexdigest())
  if k%5==0:previews.append(Image.fromarray(colors[ix].astype(np.uint8)).resize((480,384),Image.Resampling.NEAREST))
 assert len(blob)<(1048576 if pit else 900000),(folder,len(blob))
 out.write_bytes(blob);(folder/'clip.json').write_text(json.dumps(dict(bytes=len(blob),frames=len(frames),unique=len(known),source_vdp_sha256=hashes,source_rom_sha256=capture['sha256']),indent=2))
 previews[0].save(folder/'preview.gif',save_all=True,append_images=previews[1:],duration=333,loop=0)
 print(folder.name,len(blob),len(known),flush=True)
 # Only remove this task's raw temporary files after the packed output exists.
 assert folder.resolve().parent==(R/'build').resolve() and folder.name.startswith('fatal-pair-')
 for p in folder.iterdir():
  if p.suffix in ('.vdp','.wram','.state') or (p.suffix=='.png' and p.stem.isdigit()):p.unlink()
if __name__=='__main__':
 for folder in sorted((R/'build').glob('fatal-pair-*')):
  if folder.is_dir() and (folder/'capture.json').exists():pack_pair(folder)
