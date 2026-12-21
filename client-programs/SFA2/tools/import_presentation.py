"""Import stable original intro/win art without renumbering combat poses."""
import json
from pathlib import Path
from PIL import Image,ImageDraw
from graphics import sprite_canvas
R=Path(__file__).resolve().parents[1]
source=json.loads((R/'build/recovered-combat/presentation-source.json').read_text())
anchors={};result={};sheet=Image.new('RGB',(900,540),(40,40,40));draw=ImageDraw.Draw(sheet)
for row,(c,name) in enumerate(((0,'ryu'),(1,'ken'),(11,'sagat'))):
 lib=R/f'build/extracted/{name}';poses=json.loads((lib/'poses.json').read_text());mapping={}
 existing={}
 for item in poses:
  im=Image.open(lib/f"pose-{item['id']:03}.png").convert('RGBA');existing[(im.size,im.tobytes())]=item['id']
 wanted=list(map(int,(R/f'build/presentation-{c}-poses.txt').read_text().split()))
 for n,original in enumerate(wanted):
  p=R/f'build/reference-timing/presentation-art-{c}/{2412+n*30:06}'
  m=json.loads(p.with_suffix('.json').read_text());origin=m['draw_origins'][0];assert origin[2]==original,(name,original,origin)
  im=sprite_canvas(p,{6});box=im.getbbox();assert box
  im=im.crop(box);dx=box[0]-origin[0]
  if not origin[3]&64:im=im.transpose(Image.Transpose.FLIP_LEFT_RIGHT);dx=origin[0]-box[2]+1
  key=(im.size,im.tobytes());idx=existing.get(key)
  if idx is None:
   idx=len(poses);im.save(lib/f'pose-{idx:03}.png');existing[key]=idx
   poses.append(dict(id=idx,frame=int(p.name),scenario=0,width=im.width,height=im.height,source_original_pose=original,source_capture=str(p.relative_to(R)),purpose='intro/victory'))
  mapping[original]=idx;anchors[f'{name}/{idx}']=dict(dx=dx,dy=box[1]-origin[1])
  sheet.paste(im,(n*65,row*180+25),im);draw.text((n*65,row*180+5),f'{name} {original}',fill='white')
 (lib/'poses.json').write_text(json.dumps(poses,indent=2))
 result[name]={}
 for kind,s in source[name].items():
  entries=s['entries'];loop=(s['loop_target']-s['address'])//4
  assert 0<=loop<len(entries)
  result[name][kind]=dict(frames=[[1 if e[0]==255 else e[0],mapping[e[2]]] for e in entries],loop=loop if kind=='victory' else None,source=s)
 print(name,'poses',len(poses),'presentation',mapping)
(R/'build/recovered-combat/presentation.json').write_text(json.dumps(result,indent=2))
(R/'build/recovered-combat/presentation-anchors.json').write_text(json.dumps(anchors,indent=2))
counts=[len(json.loads((R/f'build/extracted/{n}/poses.json').read_text())) for n in ('ryu','ken')]
(R/'fifo_display/pose_counts.h').write_text('#ifndef SFA2_POSE_COUNTS_H\n#define SFA2_POSE_COUNTS_H\n'+''.join(f'#define G_{n}_POSES {v}\n' for n,v in zip(('RYU','KEN'),counts))+'#endif\n')
sheet.save(R/'build/presentation-art.png')
