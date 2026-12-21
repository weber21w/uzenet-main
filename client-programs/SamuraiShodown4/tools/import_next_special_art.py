"""Append stable original poses without renumbering existing fighter art."""
import json,struct,subprocess,sys,shutil,hashlib
from pathlib import Path
from PIL import Image
from graphics import sprite_canvas
R=Path(__file__).resolve().parents[1];O=R/'build/recovered-combat'
from final_roster import ROSTER as FINAL_ROSTER
roster=FINAL_ROSTER if '--final' in sys.argv else ((('dhalsim',15),) if '--dhalsim' in sys.argv else (('birdie',8),('akuma',2),('zangief',16)))
if '--fighter' in sys.argv:roster=[r for r in roster if r[0]==sys.argv[sys.argv.index('--fighter')+1]]
for name,char in roster:
 mapping={int(k):v for k,v in json.loads((O/f'{name}-pose-map.json').read_text()).items()};wanted=set()
 for folder in (R/'build/reference-timing').glob(name+'-*'):
  p=folder/'compact-steps.bin'
  if not p.exists():continue
  raw=p.read_bytes()
  for n in range(0,len(raw)-561,562):wanted.add(raw[n+4+33])
 missing=sorted(wanted-mapping.keys());print(name,len(missing),'new poses',missing,flush=True)
 plan=R/f'build/{name}-special-art-plan.txt';plan.write_text(' '.join(map(str,missing)))
 if not missing or '--plan' in sys.argv:continue
 stamp=hashlib.sha256(plan.read_bytes()).hexdigest()[:8]
 folder=R/f'build/reference-timing/{name}-special-art-{stamp}';folder.mkdir(exist_ok=True)
 subprocess.run([str(R/'build/capture-stable.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(folder),str(2400+30*len(missing)),'2400',str(char),'0','--presentation-art',str(plan)],cwd=R,check=True)
 lib=R/f'build/extracted/{name}';backup=R/f'build/before-next-specials/{name}'
 if not backup.exists():shutil.copytree(lib,backup)
 poses=json.loads((lib/'poses.json').read_text());anchors=json.loads((O/f'{name}-anchors.json').read_text())
 for n,oid in enumerate(missing):
  p=folder/f'{2412+n*30:06}';m=json.loads(p.with_suffix('.json').read_text());origin=m['draw_origins'][0];assert origin[2]==oid,(name,oid,origin)
  im=sprite_canvas(p,{6});box=im.getbbox();assert box,(name,oid)
  im=im.crop(box);dx=box[0]-origin[0]
  if not origin[3]&64:im=im.transpose(Image.Transpose.FLIP_LEFT_RIGHT);dx=origin[0]-box[2]+1
  idx=len(poses);assert idx<256;im.save(lib/f'pose-{idx:03}.png');mapping[oid]=idx
  poses.append(dict(id=idx,frame=int(p.name),scenario=0,source_original_pose=oid,source_capture=str(p.relative_to(R)),width=im.width,height=im.height))
  anchors[f'{name}/{idx}']=dict(dx=dx,dy=box[1]-origin[1])
 (lib/'poses.json').write_text(json.dumps(poses,indent=2));(O/f'{name}-anchors.json').write_text(json.dumps(anchors,indent=2));(O/f'{name}-pose-map.json').write_text(json.dumps(mapping,indent=2))
