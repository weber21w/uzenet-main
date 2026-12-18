"""Show measured drawings alongside the resident-art approximation."""
import json
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw
R=Path(__file__).resolve().parents[1];O=R/'build/actors';B=O/'sweep-recovery-opt/baseline';m=json.loads((B/'assets.json').read_text());blob=(B/'MK.DAT').read_bytes();front=(B/'FRONT.DAT').read_bytes();extra=(O/'PUNCH_EXTRA.DAT').read_bytes();art=json.loads((O/'sweep-recovery-art.json').read_text());layout=json.loads((O/'sweep-recovery-layout.json').read_text());ref=json.loads((O/'sweep-recovery-reference.json').read_text());base=len(m['poses']);pal=np.frombuffer(blob[:16],np.uint8).astype(int);colors=np.stack(((pal&7)*255//7,((pal>>3)&7)*255//7,(pal>>6)*85),-1).astype(np.uint8)
def data(a,n):
 if a<len(blob):return blob[a:a+n]
 if m['punch_extra']['slot']<=a<a+n<=m['punch_extra']['slot']+len(extra):return extra[a-m['punch_extra']['slot']:a-m['punch_extra']['slot']+n]
 r=next(r for r in m['directional_jump_extra'] if r['slot']<=a<a+n<=r['slot']+r['bytes']);return front[r['disk']+a-r['slot']:r['disk']+a-r['slot']+n]
current=json.loads((O/'assets.json').read_text())
def canvas(pid,resident=True):
 if pid<base:w=48;h=80;x=64;y=36;raw=data(m['pose_offset']+pid*3840,w*h//2)
 else:
  p=(current if resident else m)['combat_poses'][pid-base] if pid<art['base_pose_count'] else art['poses'][pid-art['base_pose_count']];w=p['width'];h=p.get('height',84);x=64+p['x_offset'];y=36+p.get('y_offset',0);raw=data(p['offset'],w*h//2) if 'offset' in p else bytes.fromhex(p['payload'])[:w*h//2]
 raw=np.frombuffer(raw,np.uint8).reshape(h,w//2);pixels=np.stack((raw>>4,raw&15),-1).reshape(h,w);out=np.zeros((124,160),np.uint8);out[y:y+h,x:x+w]=pixels;return Image.fromarray(colors[out])
for f,c in enumerate(art['cases']):
 event=next(r['field']-ref['cases'][f]['contact'] for r in ref['cases'][f]['events'] if r['field']>=ref['cases'][f]['contact']);ko=layout['tables']['ko'][f][3];times=[0,event,len(c['steps'])//3,ko,min(len(c['steps'])-1,ko+4),len(c['steps'])-2];sheet=Image.new('RGB',(960,280));d=ImageDraw.Draw(sheet)
 for col,t in enumerate(times):
  sheet.paste(canvas(c['steps'][t][0],False),(col*160,16));sheet.paste(canvas(layout['sweep_sequences'][f][t][0]),(col*160,156));d.text((col*160+3,2),f'native field {t}',fill='white');d.text((col*160+3,142),'resident approximation',fill='white')
 sheet.save(O/'sweep-recovery-opt'/('comparison-'+c['fighter']+'.png'))
