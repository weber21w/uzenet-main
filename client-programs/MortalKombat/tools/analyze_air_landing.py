"""Find existing resident art matching native jump-kick landing sprites."""
import json,struct
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw
from megadrive_graphics import VDP
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
m=json.loads((O/'assets.json').read_text());blob=(O/'MK.DAT').read_bytes();ref=json.loads((O/'air-kick-motion-reference.json').read_text())
def rgb(a):return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*85),-1)
colors=rgb(np.frombuffer(blob[:16],np.uint8).astype(int));lookup=((rgb(np.arange(256))[:,None]-colors[1:])**2).sum(2).argmin(1)+1
def trim(pixels):
 y,x=np.nonzero(pixels);return pixels[y.min():y.max()+1,x.min():x.max()+1] if len(x) else None
def old_pixels(ident,p):
 if ident<len(m['poses']):off=m['pose_offset']+ident*3840;w=48;h=80
 else:off=p['offset'];w=p['width'];h=p.get('height',84)
 if off+w*h//2>len(blob):return None
 a=np.frombuffer(blob[off:off+w*h//2],np.uint8).reshape(h,w//2)
 return trim(np.stack((a>>4,a&15),-1).reshape(h,w))
cases=[];sheet=Image.new('RGB',(640,7*160));draw=ImageDraw.Draw(sheet)
for f,name in enumerate(m['fighters']):
 case=next(c for c in ref['cases'] if c['fighter']==name and c['direction']==7 and c['mode']=='hit')
 landing=next(r for r in case['trace'] if r['return_pc']==0xb62c);frame=landing['field']+1
 path=R/f'build/air-kick-art-{name}/{frame:06d}.vdp';v=VDP(path);ram=path.with_suffix('.wram').read_bytes();word=lambda a:struct.unpack_from('<H',ram,a)[0]
 origin=m['walk_origins'][f];hs=int(v.words[((v.r[13]&63)*1024+400)//2]);hs=hs-65536 if hs>=32768 else hs
 root=word(0xcb48)+hs-origin['x_calibration'];canvas=Image.new('RGBA',(768,256))
 for s in reversed(v.sprites()):
  if s['palette']==0 and s['w']>=16:canvas.alpha_composite(s['image'],(s['x']+224,s['y']))
 a=np.asarray(canvas.crop((root+96,origin['crop_top']-63,root+416,origin['crop_top']+154)).resize((160,124),Image.Resampling.NEAREST)).astype(int)
 q=(a[:,:,0]*7+127)//255|((a[:,:,1]*7+127)//255)<<3|((a[:,:,2]*3+127)//255)<<6
 pixels=lookup[q].astype(np.uint8);pixels[a[:,:,3]==0]=0;native=trim(pixels)
 matches=[];nearest=[]
 for ident,p in enumerate(m['poses']+m['combat_poses']):
  if p.get('fighter')!=name:continue
  other=old_pixels(ident,p)
  if other is None:continue
  if np.array_equal(other,native):matches.append(ident)
  if other.shape==native.shape:nearest.append((int((other!=native).sum()),ident))
 nearest.sort()
 cases.append(dict(fighter=name,native_frame=frame,native_pose=landing['pose'],height=native.shape[0],width=native.shape[1],matches=matches,nearest=nearest[:4]))
 sheet.paste(Image.fromarray(colors[pixels].astype(np.uint8)).resize((320,248),Image.Resampling.NEAREST).crop((85,85,320,245)),(0,f*160))
 draw.text((250,f*160+8),name+' '+str(matches or nearest[:2]),fill='white')
 print(cases[-1],flush=True)
(O/'air-landing-art-analysis.json').write_text(json.dumps(dict(cases=cases),indent=2));sheet.save(O/'air-landing-art-analysis.png')
