"""Check alternate bank coverage, transparency, facing and capacity; render previews."""
import hashlib,json
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo'
m=json.loads((O/'assets.json').read_text());data=(O/'WALK.DAT').read_bytes()
def pixels(r,key):
 w=r.get('width',32);h=r.get('height',m['sprite_height']);a=m['archive_fighters'][r['fighter']][key=='alternate_offset']+r['offset']-m['sprite_offset']
 b=np.frombuffer(data[a:a+w*h//2],np.uint8).reshape(h,w//2)
 p=np.empty((h,w),np.uint8);p[:,::2]=b>>4;p[:,1::2]=b&15
 return p
changed=[0]*len(m['fighter_registry']);total=[0]*len(changed)
for r in m['sprites']+m['pose_library']:
 assert r['alternate_offset']==r['offset']+m['alternate_graphics_delta']
 a=pixels(r,'offset');b=pixels(r,'alternate_offset')
 assert np.array_equal(a==0,b==0),r
 assert not np.any(b==15),r
 changed[r['fighter']]+=int(np.count_nonzero(a!=b));total[r['fighter']]+=a.size
lib=m['pose_library']
for a,b in zip(lib[::2],lib[1::2]):
 assert not a['flipped'] and b['flipped']
 assert np.array_equal(pixels(a,'alternate_offset')[:,::-1],pixels(b,'alternate_offset'))
assert all(changed) and m['asset_bytes']<m['audio_music_slot']
pal=np.array(m['palettes'],np.uint16)
rgb=np.stack(((pal&7)*255//7,((pal>>3)&7)*255//7,(pal>>6)*85),axis=-1).astype(np.uint8)
canvas=Image.new('RGB',(100*len(changed),180),(24,24,24));draw=ImageDraw.Draw(canvas)
roster=json.loads((R/'assets/fighters.json').read_text())
for f in range(len(changed)):
 r=next(r for r in lib if r['fighter']==f and r['pose']==0 and not r['flipped'])
 draw.text((f*100+4,3),roster[f]['name'],fill='white')
 for j,key in enumerate(('offset','alternate_offset')):
  p=pixels(r,key);im=Image.fromarray(rgb[p]);mask=Image.fromarray(np.uint8(p!=0)*255)
  canvas.paste(im,(f*100+j*48,154-p.shape[0]),mask)
canvas.resize((200*len(changed),360),Image.Resampling.NEAREST).save(O/'fighter-colors.png')
report=dict(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),images=len(m['sprites'])+len(lib),changed_pixels=changed,total_pixels=total,extra_spi_bytes=m['alternate_graphics_bytes'],remaining_before_framebuffers=m['audio_music_slot']-m['asset_bytes'])
(O/'fighter-color-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
