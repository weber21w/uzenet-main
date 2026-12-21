"""Replace only fixed-size VS pages; retain every archive offset and bank."""
import hashlib,json
from pathlib import Path
from export_frontend import versus,versus_lettering
import numpy as np
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
m=json.loads((O/'assets.json').read_text());p=O/'WALK.DAT';count=len(m['fighter_registry'])
offsets=m['archive_versus'];start=offsets[0];end=start+count*count*25600
assert offsets==[start+i*25600 for i in range(count*count)]
before=p.read_bytes();stages=[before[s:s+51200] for s in m['archive_stages']]
names,logo=versus_lettering(O,m);pages=0
with p.open('r+b') as f:
 for i,data in enumerate(versus(O,m,stages)):
  assert len(data)==25600
  a,b=divmod(i,count);packed=np.frombuffer(data,np.uint8).reshape(128,200)
  pixels=np.empty((128,400),np.uint8);pixels[:,::2]=packed>>4;pixels[:,1::2]=packed&15
  for im,x,y,color in ((names[a],152-names[a].width//2,102,m['hud_colors']['LIFE']),
                       (names[b],248-names[b].width//2,102,m['hud_colors']['LIFE']),
                       (logo,200-logo.width//2,49,m['hud_colors']['LIGHT'])):
   assert 120<=x and x+im.width<=280 and y+im.height<=128
   assert np.all(pixels[y:y+im.height,x:x+im.width][np.asarray(im)[:,:,3]!=0]==color)
  f.seek(offsets[i]);f.write(data);pages+=1
assert pages==count*count
after=p.read_bytes();assert len(after)==len(before) and after[:start]==before[:start] and after[end:]==before[end:]
report=dict(passed=True,archive_sha256=hashlib.sha256(after).hexdigest(),pages=pages,characters=count,
 name_color='red',vs_color='white',font='SNES BG3 large italic font from vs-ryu/001560',
 name_sizes=[list(im.size) for im in names],max_name_size=[64,14],all_letter_pixels_verified=True,
 unchanged_non_versus_bytes=len(after)-(end-start),archive_growth_bytes=0)
(O/'versus-art-checks.json').write_text(json.dumps(report,indent=2));print(report)
