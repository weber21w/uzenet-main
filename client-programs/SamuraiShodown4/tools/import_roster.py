"""Plan and import stable ROM pose captures for the two new sequence fighters."""
import csv,json,struct,sys
from pathlib import Path
from PIL import Image
from graphics import sprite_canvas
R=Path(__file__).resolve().parents[1];O=R/'build/recovered-combat';ROM=(R/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes()
def word(b,p):return int.from_bytes(b[p:p+2],'little')
selectors=[12,13,19,20,21,22,23,24,25,34,1,2,3,4,5,6,7,8,9,18,31]
presentation=json.loads((O/'presentation-source.json').read_text())
for name,character in ((('gen',17),('guy',7),('dan',12),('m-bison',10)) if '--expanded' in sys.argv else (('charlie',3),('chun-li',4))):
 wanted=set()
 for suffix in (('-expanded',) if '--expanded' in sys.argv else ('','-long','-charge','-supers')):
  p=R/f'build/reference-timing/{name}{suffix}/motion-steps.csv'
  for row in csv.reader(p.open()):
   if int(row[0])>=2400:wanted.add(bytes.fromhex(row[2])[33])
 ram=(R/f'build/reference-timing/reactions-{name}/initial.wram').read_bytes();b=ram[0x980:0xa80];base=word(b,246);bank=(b[238]-126)*65536
 table=base+word(ROM,0x1f9fbc+character*2)
 for script in selectors:
  q=base+word(ram,bank+table+script*2)
  for _ in range(64):
   duration,flags,pose,shape=ram[bank+q:bank+q+4];wanted.add(pose);q+=4
   if flags&128:break
 for source in presentation[name].values():wanted.update(e[2] for e in source['entries'])
 wanted=sorted(wanted);plan=R/f'build/{name}-poses.txt'
 if '--plan' in sys.argv:
  plan.write_text(' '.join(map(str,wanted)));print(name,len(wanted),wanted);continue
 assert wanted==list(map(int,plan.read_text().split()))
 lib=R/f'build/extracted/{name}';lib.mkdir(exist_ok=True);poses=[];anchors={};mapping={}
 for index,original in enumerate(wanted):
  path=R/f'build/reference-timing/{name}-art/{2412+index*30:06}'
  meta=json.loads(path.with_suffix('.json').read_text());origin=meta['draw_origins'][0];assert origin[2]==original,(name,original,origin)
  im=sprite_canvas(path,{6});box=im.getbbox();assert box,(name,original)
  im=im.crop(box);dx=box[0]-origin[0]
  if not origin[3]&64:im=im.transpose(Image.Transpose.FLIP_LEFT_RIGHT);dx=origin[0]-box[2]+1
  im.save(lib/f'pose-{index:03}.png');mapping[original]=index;anchors[f'{name}/{index}']=dict(dx=dx,dy=box[1]-origin[1])
  poses.append(dict(id=index,frame=int(path.name),scenario=0,source_original_pose=original,source_capture=str(path.relative_to(R)),width=im.width,height=im.height))
 (lib/'poses.json').write_text(json.dumps(poses,indent=2));(O/f'{name}-anchors.json').write_text(json.dumps(anchors,indent=2));(O/f'{name}-pose-map.json').write_text(json.dumps(mapping,indent=2))
 p=O/'presentation.json';d=json.loads(p.read_text());d[name]={}
 for kind,s in presentation[name].items():
  loop=(s['loop_target']-s['address'])//4
  if kind=='victory':assert 0<=loop<len(s['entries'])
  d[name][kind]=dict(frames=[[1 if e[0]==255 else e[0],mapping[e[2]]] for e in s['entries']],loop=loop if kind=='victory' else None,source=s)
 p.write_text(json.dumps(d,indent=2));print(name,'imported',len(poses),'stable poses')
