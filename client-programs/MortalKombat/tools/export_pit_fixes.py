"""Replace mistimed Pit inputs with verified native falls; preserve archive offsets."""
import hashlib,json,struct
from pathlib import Path
import numpy as np
from PIL import Image
from megadrive_graphics import VDP
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
meta=json.loads((O/'fatalities.json').read_text());data=bytearray((O/'FATAL.DAT').read_bytes());pal=np.frombuffer((O/'MK.DAT').read_bytes()[:16],np.uint8).astype(int)
def rgb(a):return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*85),-1)
colors=rgb(pal);lookup=((rgb(np.arange(256))[:,None]-colors[1:])**2).sum(2).argmin(1)+1
camera=[]
for victim in range(7):
 folder=R/f'build/pit-corrected-{victim}';capture=json.loads((folder/'capture.json').read_text());clip=bytearray(800);trace=[];hashes=[];pictures=[]
 for t,record in enumerate(capture['frames']):
  path=folder/Path(record['file']).with_suffix('.vdp');v=VDP(path);ram=path.with_suffix('.wram').read_bytes();trace.append([struct.unpack_from('<h',ram,a)[0] for a in (0xcb4c,0xcc4c)])
  sprites=[s for s in v.sprites() if (s['palette']==1 and s['w']>=16) or (s['palette']==2 and s['y']>=80)]
  im=v.background().convert('RGBA');im.alpha_composite(v.sprite_canvas(sprites));a=np.asarray(im.resize((160,128),Image.Resampling.NEAREST)).astype(int)
  q=(a[:,:,0]*7+127)//255|((a[:,:,1]*7+127)//255)<<3|((a[:,:,2]*3+127)//255)<<6;ix=lookup[q].astype(np.uint8)
  struct.pack_into('<IBBBB',clip,t*8,len(clip),0,0,160,128);clip.extend(((ix[:,::2]<<4)|ix[:,1::2]).tobytes());hashes.append(hashlib.sha256(path.read_bytes()).hexdigest())
  if t%5==0:pictures.append(Image.fromarray(colors[ix].astype(np.uint8)).resize((480,384),Image.Resampling.NEAREST))
 assert len(trace)==100 and min(y[1] for y in trace)<0 and trace[-1][1]>=600,('Not a Pit fatality',victim,trace)
 camera.append(next(t*4 for t,row in enumerate(trace) if row[0]!=trace[0][0]))
 c=meta['clips'][49+victim];assert len(clip)==c['bytes'];data[c['offset']:c['offset']+len(clip)]=clip
 c.update(source_vdp_sha256=hashes,source_capture_version=2,native_y_trace=trace,camera_cut_field=camera[-1])
 pictures[0].save(O/f'pit-corrected-{victim}.gif',save_all=True,append_images=pictures[1:],duration=333,loop=0)
(O/'FATAL.DAT').write_bytes(data);(O/'fatalities.json').write_text(json.dumps(meta,indent=2))
(O/'pit_fixes.h').write_text('static const u8 mk_pit_camera_fields[7] PROGMEM={'+','.join(map(str,camera))+'};\n')
print('Verified Pit victims',len(camera),camera)
