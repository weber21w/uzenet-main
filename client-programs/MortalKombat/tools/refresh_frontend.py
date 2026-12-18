"""Rebuild frontend while preserving jump caches; add shared presentation art."""
import json,re,struct,subprocess,sys
from pathlib import Path
import numpy as np
from PIL import Image
from megadrive_graphics import VDP
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
# Keep the previous complete pack recoverable if an export/size check fails.
paths=[O/n for n in ('FRONT.DAT','front_assets.h','frontend.json','assets.json','directional_jump_assets.h','presentation_assets.h')]
backup={p:p.read_bytes() if p.exists() else None for p in paths}
try:
 m=json.loads((O/'assets.json').read_text());old=(O/'FRONT.DAT').read_bytes()
 chunks=[old[r['disk']:r['disk']+r['bytes']] for r in m['directional_jump_extra']]
 subprocess.run([sys.executable,str(R/'tools/export_frontend.py')],check=True)
 blob=bytearray((O/'FRONT.DAT').read_bytes());header=''
 for i,(r,data) in enumerate(zip(m['directional_jump_extra'],chunks)):
  r['disk']=len(blob);blob.extend(data)
  for key in ('disk','slot','bytes'):header+=f'#define MK_JUMP_EXTRA{i}_{key.upper()} {r[key]}UL\n'
 (O/'directional_jump_assets.h').write_text(header)
 glyphs=re.search(r'\{([^}]+)\}',(O/'continue_font.h').read_text())[1]
 effects=bytearray(map(int,glyphs.split(',')));slot=64*65536-10000;poses=[]
 pal=np.frombuffer((O/'MK.DAT').read_bytes()[:16],np.uint8).astype(int)
 def rgb(a):return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*85),-1)
 lookup=((rgb(np.arange(256))[:,None]-rgb(pal)[1:])**2).sum(2).argmin(1)+1
 for t in (2560,2564,2568,2572):
  v=VDP(R/f'build/endurance-7/{t:06}.vdp');im=v.sprite_canvas([s for s in v.sprites() if s['palette']==1 and s['y']>32]);im=im.crop(im.getbbox())
  im=im.resize(((im.width+1)//2,round(im.height*4/7)),Image.Resampling.NEAREST)
  a=np.asarray(im).astype(int);q=(a[:,:,0]*7+127)//255|((a[:,:,1]*7+127)//255)<<3|((a[:,:,2]*3+127)//255)<<6
  p=lookup[q].astype(np.uint8);p[a[:,:,3]==0]=0
  if p.shape[1]%2:p=np.pad(p,((0,0),(0,1)))
  h,w=p.shape;poses.append((slot+len(effects),w,(24-w//2)&~1,h,76-h))
  for view in (p,p[:,::-1]):effects.extend(((view[:,::2]<<4)|view[:,1::2]).tobytes())
  for view in (p,p[:,::-1]):
   for row in view:
    xs=np.flatnonzero(row);effects.extend((int(xs[0])&~1,(int(xs[-1])+2)&~1) if len(xs) else (0,0))
 assert len(effects)<=10000
 disk=len(blob);blob.extend(effects)
 (O/'presentation_assets.h').write_text(f'#define MK_EFFECTS_SLOT {slot}UL\n#define MK_EFFECTS_DISK {disk}UL\n#define MK_EFFECTS_BYTES {len(effects)}UL\nstatic const MkCombatPose mk_flame_poses[4] PROGMEM={{'+','.join('{%dUL,%d,%d,%d,%d}'%p for p in poses)+'};\n')
 (O/'FRONT.DAT').write_bytes(blob)
 p=O/'front_assets.h';p.write_text(re.sub(r'#define MK_FRONT_BYTES \d+UL',f'#define MK_FRONT_BYTES {len(blob)}UL',p.read_text()))
 front=json.loads((O/'frontend.json').read_text());front.update(bytes=len(blob),directional_jump_extra=m['directional_jump_extra'],effects_disk=disk,effects_slot=slot,effects_bytes=len(effects),flame_poses=poses)
 (O/'frontend.json').write_text(json.dumps(front,indent=2));(O/'assets.json').write_text(json.dumps(m,indent=2))
except Exception:
 for p,data in backup.items():
  if data is None:p.unlink(missing_ok=True)
  else:p.write_bytes(data)
 raise
