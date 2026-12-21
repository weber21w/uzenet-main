"""Stable ROM artwork for throws, dizzy, and the next three fighters.

Use --plan before --capture; --import retains every existing pose ID.
"""
import csv,hashlib,json,subprocess,sys
from pathlib import Path
from PIL import Image
from graphics import sprite_canvas
from prepare_interactions import ROOT as R,ROSTER,ROM,word
O=R/'build/recovered-combat'
from final_roster import ROSTER as FINAL_ROSTER
EXPANDED=('birdie','akuma','zangief','dhalsim')+tuple(n for n,_ in FINAL_ROSTER)
if '--fighter' in sys.argv:ROSTER=[r for r in ROSTER if r[0]==sys.argv[sys.argv.index('--fighter')+1]]
SELECTORS=[12,13,19,20,21,22,23,24,25,34,1,2,3,4,5,6,7,8,9,18,31]

def source_ram(name):
    return next(p.read_bytes() for p in sorted((R/f'build/reference-timing/throw-{name}').glob('*.wram')) if int(p.stem)>=2420)

if '--plan' in sys.argv:
    interactions=json.loads((O/'interaction-source.json').read_text())
    presentation=json.loads((O/'presentation-source.json').read_text())
    for name,c in ROSTER:
        wanted=set(map(int,(R/f'build/{name}-interaction-poses.txt').read_text().split()))
        ram=source_ram(name);b=ram[0x700:0x800];base=word(b,246);bank=(b[238]-126)*65536
        table=base+word(ROM,0x1f9fbc+c*2);zero=base+word(ram,bank+table)
        victim=[ram[bank+zero+n*4+2] for n in range(10)];wanted.update(victim)
        interactions[name]['victim_poses']=victim
        if name=='sagat':wanted.update([43,114])
        if name in EXPANDED:
            folder=R/f'build/reference-timing/{name}-normals'
            for row in csv.reader((folder/'motion-steps.csv').open()):
                if int(row[0])>=2400:wanted.add(bytes.fromhex(row[2])[33])
            for selector in SELECTORS:
                q=base+word(ram,bank+table+selector*2)
                for _ in range(64):
                    e=ram[bank+q:bank+q+4];wanted.add(e[2]);q+=4
                    if e[1]&128:break
            folder=R/f'build/reference-timing/celebrate-{c}'
            if name=='dhalsim':folder=R/'build/reference-timing/celebrate-dhalsim'
            rows=list(csv.reader((folder/'motion-steps.csv').open()));presentation[name]={}
            for kind in ('intro','victory'):
                row=next(r for r in rows if (bytes.fromhex(r[2])[5]==14 if kind=='intro' else bytes.fromhex(r[2])[5:7]==b'\x08\x06'))
                actor=bytes.fromhex(row[2]);address=word(actor,26)
                path=next(p for p in sorted(folder.glob('*.wram')) if int(p.stem)>=int(row[0]));raw=path.read_bytes();entries=[];q=address
                for _ in range(64):
                    e=list(raw[q:q+4]);entries.append(e);wanted.add(e[2]);q+=4
                    if e[1]&128:break
                presentation[name][kind]=dict(address=address,entries=entries,loop_target=word(raw,q)+word(actor,246),source=str(path.relative_to(R)),source_sha256=hashlib.sha256(raw).hexdigest())
        (R/f'build/{name}-interaction-art-plan.txt').write_text(' '.join(map(str,sorted(wanted))))
        print(name,len(wanted),'stable poses')
    (O/'interaction-source.json').write_text(json.dumps(interactions,indent=2))
    (O/'presentation-source.json').write_text(json.dumps(presentation,indent=2))

if '--capture' in sys.argv:
    inc=['tools/vendor/snes9x'+p for p in ('','/libretro','/libretro/libretro-common/include','/apu','/apu/bapu')]
    subprocess.run(['C:/mingw32/bin/g++.exe','-O2','-std=c++11','-D__LIBRETRO__',*['-I'+p for p in inc],'tools/capture_roster.cpp','tools/vendor/snes9x/libretro/snes9x_libretro.dll','-static','-o','build/capture-stable.exe'],cwd=R,check=True)
    for name,c in ROSTER:
        plan=R/f'build/{name}-interaction-art-plan.txt';count=len(plan.read_text().split())
        folder=R/f'build/reference-timing/{name}-interaction-art';folder.mkdir(exist_ok=True)
        print('Art',name,count,flush=True)
        subprocess.run([str(R/'build/capture-stable.exe'),'assets/Street Fighter Alpha 2 (USA).sfc',str(folder),str(2400+30*count),'2400',str(c),'0','--presentation-art',str(plan)],cwd=R,check=True)

if '--import' in sys.argv:
    anchors=json.loads((O/'interaction-anchors.json').read_text());mapping=json.loads((O/'interaction-pose-map.json').read_text());present=json.loads((O/'presentation.json').read_text());src=json.loads((O/'presentation-source.json').read_text())
    for name,c in ROSTER:
        lib=R/f'build/extracted/{name}';lib.mkdir(exist_ok=True)
        path=lib/'poses.json';poses=json.loads(path.read_text()) if path.exists() else []
        original={p['source_original_pose']:p['id'] for p in poses if isinstance(p.get('source_original_pose'),int)}
        images={}
        for p in poses:
            im=Image.open(lib/f"pose-{p['id']:03}.png").convert('RGBA');images[im.size,im.tobytes()]=p['id']
        wanted=list(map(int,(R/f'build/{name}-interaction-art-plan.txt').read_text().split()));mapping[name]={}
        for n,oid in enumerate(wanted):
            p=R/f'build/reference-timing/{name}-interaction-art/{2412+n*30:06}'
            m=json.loads(p.with_suffix('.json').read_text());origin=m['draw_origins'][0];assert origin[2]==oid,(name,oid,origin)
            im=sprite_canvas(p,{6});box=im.getbbox()
            if not box and name=='dhalsim' and oid==123:box=(origin[0],origin[1],origin[0]+2,origin[1]+2)
            assert box,(name,oid)
            im=im.crop(box);dx=box[0]-origin[0]
            if not origin[3]&64:im=im.transpose(Image.Transpose.FLIP_LEFT_RIGHT);dx=origin[0]-box[2]+1
            idx=original.get(oid,images.get((im.size,im.tobytes()),len(poses)))
            item=dict(id=idx,frame=int(p.name),scenario=0,source_original_pose=oid,source_capture=str(p.relative_to(R)),width=im.width,height=im.height)
            if idx==len(poses):poses.append(item)
            else:poses[idx].update(item)
            im.save(lib/f'pose-{idx:03}.png');mapping[name][oid]=idx;anchors[f'{name}/{idx}']=dict(dx=dx,dy=box[1]-origin[1])
        path.write_text(json.dumps(poses,indent=2));print(name,len(poses),'total poses')
        if name in EXPANDED:
            (O/f'{name}-pose-map.json').write_text(json.dumps(mapping[name],indent=2))
            (O/f'{name}-anchors.json').write_text(json.dumps({k:v for k,v in anchors.items() if k.startswith(name+'/')},indent=2))
            present[name]={}
            for kind,s in src[name].items():
                loop=(s['loop_target']-s['address'])//4
                if kind=='victory':assert 0<=loop<len(s['entries'])
                present[name][kind]=dict(frames=[[1 if e[0]==255 else e[0],mapping[name][e[2]]] for e in s['entries']],loop=loop if kind=='victory' else None,source=s)
    (O/'interaction-anchors.json').write_text(json.dumps(anchors,indent=2));(O/'interaction-pose-map.json').write_text(json.dumps(mapping,indent=2));(O/'presentation.json').write_text(json.dumps(present,indent=2))
    counts=[len(json.loads((R/f'build/extracted/{n}/poses.json').read_text())) for n in ('ryu','ken')]
    (R/'fifo_display/pose_counts.h').write_text('#ifndef SFA2_POSE_COUNTS_H\n#define SFA2_POSE_COUNTS_H\n'+''.join(f'#define G_{n}_POSES {v}\n' for n,v in zip(('RYU','KEN'),counts))+'#endif\n')
