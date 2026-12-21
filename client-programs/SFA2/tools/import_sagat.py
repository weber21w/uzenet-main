import csv,json,struct,hashlib
from pathlib import Path
from collections import defaultdict,Counter
import sys
sys.path.insert(0,'tools')
from graphics import sprite_canvas
from PIL import Image
import numpy as np
R=Path('.');d=R/'build/reference-timing/sagat';out=R/'build/recovered-combat';lib=R/'build/extracted/sagat';lib.mkdir(exist_ok=True)
# Prefer stable visible origins; exact source pixels and anchors are retained.
candidates=defaultdict(Counter);examples={}
if '--supplement' in sys.argv:
 old=json.loads((lib/'poses.json').read_text());oldanchors=json.loads((out/'sagat-anchors.json').read_text())
 for item in old:
  im=Image.open(lib/f"pose-{item['id']:03}.png").convert('RGBA');a=oldanchors[f"sagat/{item['id']}"];key=(im.size,im.tobytes(),a['dx'],a['dy']);candidates[item['source_original_pose']][key]=10;examples[item['source_original_pose'],key]=(Path(item['source_capture']),im)

for folder,actor,pal in ((d,0,6),(R/'build/reference-timing/sagat-held-art',0,6),(R/'build/reference-timing/reactions-sagat',1,7),(R/'build/reference-timing/guards-sagat',1,7),(R/'build/reference-timing/sagat-reaction-art3',1,7)):
 if '--supplement' in sys.argv and folder.name!='sagat-reaction-art3':continue
 last=None
 for p in sorted(folder.glob('*.json')):
  m=json.loads(p.read_text());o=m['draw_origins'][actor];stable=o[2:]==last;last=o[2:]
  if not stable and actor==0:continue
  im=sprite_canvas(p.with_suffix(''),{pal});bb=im.getbbox()
  if not bb:continue
  im=im.crop(bb);dx=bb[0]-o[0]
  if not o[3]&64:im=im.transpose(Image.Transpose.FLIP_LEFT_RIGHT);dx=o[0]-bb[2]+1
  key=(im.size,im.tobytes(),dx,bb[1]-o[1]);candidates[o[2]][key]+=100 if folder.name=="sagat-reaction-art3" else 1;examples[o[2],key]=(p,im)
mapping={};anchors={};poses=[]
for pose,choices in sorted(candidates.items()):
 k=choices.most_common(1)[0][0];p,im=examples[pose,k];idx=len(poses);im.save(lib/f'pose-{idx:03}.png');mapping[pose]=idx;anchors[f'sagat/{idx}']=dict(dx=k[2],dy=k[3]);poses.append(dict(id=idx,frame=int(p.stem),scenario=0,source_original_pose=pose,source_capture=str(p),width=im.width,height=im.height))
(lib/'poses.json').write_text(json.dumps(poses,indent=2));(out/'sagat-anchors.json').write_text(json.dumps(anchors,indent=2));(out/'sagat-pose-map.json').write_text(json.dumps(mapping,indent=2))
print('Sagat poses',len(poses),'original IDs',sorted(mapping))

