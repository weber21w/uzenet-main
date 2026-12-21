"""Import original Alpha Counter poses, timelines, boxes and attack records."""
import json,struct,subprocess,hashlib
from pathlib import Path
from PIL import Image
from graphics import sprite_canvas
from next_special_data import R,load,word
from export_special_impacts import impact
O=R/'build/recovered-combat'
IDS=[0,1,11,3,4,17,7,12,10,8,2,16,15,5,9,13,6,14]
anchors=json.loads((O/'alpha-anchors.json').read_text()) if (O/'alpha-anchors.json').exists() else {}
for fighter,char in zip(json.loads((R/'assets/fighters.json').read_text()),IDS):
 name=fighter.get('key',fighter['name'].lower());folder=R/f'build/reference-timing/alpha-counter-{name}'
 cases=load(folder);chosen=[]
 for kind in ('punch','kick'):
  c=next(c for c in cases if c['name'].startswith(kind) and any(r['a'][6]==14 and r['a'][190]==96 for r in c['rows']))
  seq=[r for r in c['rows'] if r['active'] and r['a'][6]==14 and r['a'][190]==96]
  assert seq and len(seq)<256,(name,kind,len(seq));chosen.append((c,seq))
 wanted=sorted({r['a'][33] for _,seq in chosen for r in seq})
 mp=O/f'alpha-{name}-poses.json';mapping=json.loads(mp.read_text()) if mp.exists() else {}
 missing=[p for p in wanted if str(p) not in mapping]
 lib=R/f'build/extracted/{name}';poses=json.loads((lib/'poses.json').read_text())
 if missing:
  plan=R/f'build/alpha-{name}-art.txt';plan.write_text(' '.join(map(str,missing)))
  stamp=hashlib.sha256(plan.read_bytes()).hexdigest()[:8];art=R/f'build/reference-timing/alpha-art-{name}-{stamp}';art.mkdir(exist_ok=True)
  with (art/'capture.log').open('w') as log:
   subprocess.run([str(R/'build/capture-stable.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(art),str(2400+30*len(missing)),'2400',str(char),'0','--presentation-art',str(plan)],cwd=R,stdout=log,stderr=subprocess.STDOUT,check=True)
  for n,oid in enumerate(missing):
   p=art/f'{2412+n*30:06}';m=json.loads(p.with_suffix('.json').read_text());origin=m['draw_origins'][0];assert origin[2]==oid
   im=sprite_canvas(p,{6});box=im.getbbox()
   if not box:box=(origin[0],origin[1],origin[0]+2,origin[1]+1);im=Image.new('RGBA',(2,1))
   else:im=im.crop(box)
   dx=box[0]-origin[0]
   if not origin[3]&64:im=im.transpose(Image.Transpose.FLIP_LEFT_RIGHT);dx=origin[0]-box[2]+1
   idx=len(poses);assert idx<256;im.save(lib/f'pose-{idx:03}.png');mapping[str(oid)]=idx
   poses.append(dict(id=idx,frame=int(p.name),scenario=0,width=im.width,height=im.height,source_original_pose=oid,source_capture=str(p.relative_to(R)),purpose='Alpha Counter'))
   anchors[f'{name}/{idx}']=dict(dx=dx,dy=box[1]-origin[1])
  (lib/'poses.json').write_text(json.dumps(poses,indent=2));mp.write_text(json.dumps(mapping,indent=2))
 frames=[];combat=[];profiles=[];evidence=[]
 for c,seq in chosen:
  profiles.append([len(frames),len(seq)]);x0=word(seq[0]['a'],9);lastx=0
  for r in seq:
   b=r['a'];desc=r['desc'];raw=r['attack'] if desc[3] else b'';bank=(b[238]-126)*65536;boxes=[];face=bool(b[19]&64)
   for slot in range(4):
    q=bank+word(b,214+slot*2)+desc[slot]*(28 if slot==3 else 4)
    box=list(struct.unpack('bbbB',raw[:4] if slot==3 and raw else c['initial'][q:q+4])) if desc[slot] else [0]*4
    if not face:box[0]=-box[0]
    boxes.append(box)
   v=impact(raw) if raw else [0]*13
   record=b''.join(struct.pack('bbbB',*box) for box in boxes)+bytes([sum(1<<n for n in range(4) if desc[n])]+v[:8]+[v[12]]+v[8:12]+[desc[11]])
   if list(record) not in combat:combat.append(list(record))
   x=round((word(b,9)-x0)*(1 if face else -1)*25/32);dx=x-lastx;lastx=x
   flags=int(bool(r['pause']))|(8 if raw and raw[7]&128 else 4 if raw and not (b[19]^raw[7])&64 else 0)
   frames.append([mapping[str(b[33])],max(0,round((word(b,76)-word(b,12))*5/7)),dx,flags,combat.index(list(record))])
  evidence.append(dict(case=c['name'],first=seq[0]['t'],last=seq[-1]['t'],updates=len(seq)))
 assert len(combat)<256
 (O/f'alpha-{name}.json').write_text(json.dumps(dict(profiles=profiles,frames=frames,combat=combat,evidence=evidence,meter_cost=48,source_sha256={p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in (folder/'compact-steps.bin',folder/'initial.wram',folder/'plan.json')}),indent=2))
 (O/'alpha-anchors.json').write_text(json.dumps(anchors,indent=2))
 print(name,len(frames),'updates',len(combat),'shapes',len(missing),'poses',flush=True)
counts=[len(json.loads((R/f'build/extracted/{n}/poses.json').read_text())) for n in ('ryu','ken')]
(R/'fifo_display/pose_counts.h').write_text('#ifndef SFA2_POSE_COUNTS_H\n#define SFA2_POSE_COUNTS_H\n'+''.join(f'#define G_{n}_POSES {v}\n' for n,v in zip(('RYU','KEN'),counts))+'#endif\n')
