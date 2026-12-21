"""Recover air Tatsumaki animation and 8.8 physics from original execution."""
import csv, hashlib, itertools, json, struct
from pathlib import Path
from PIL import Image
from graphics import sprite_canvas
from export_motion_profiles import key
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/recovered-combat'
ROM=(ROOT/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes()
def w(b,p):return int.from_bytes(b[p:p+2],'little')
def s(b,p):return int.from_bytes(b[p:p+2],'little',signed=True)
def main():
    shapes=[];frames=[];profiles=[];raws=[];anchors={};vectors=[];provenance={};summary=[]
    for char,name in enumerate(('ryu','ken')):
        folder=ROOT/f'build/reference-timing/air-{name}-0';ram=(folder/'initial.wram').read_bytes()
        rows=[(int(r[0]),bytes.fromhex(r[2])) for r in csv.reader((folder/'motion-steps.csv').open())]
        active={int(r[0]) for r in csv.reader((folder/'motion-frames.csv').open())}
        attacks={int(r[0]):r[2] for r in csv.reader((folder/'special-attacks.csv').open())}
        selected=[(t,r) for t,r in rows if r[6]==14 and r[0xb6]==6 and t in active]
        library=ROOT/f'build/extracted/{name}';poses=json.loads((library/'poses.json').read_text())
        images={key(Image.open(library/f'pose-{p["id"]:03}.png').convert('RGBA')):p['id'] for p in reversed(poses)}
        mapping={};needed={r[0x21] for _,r in selected}
        for path in sorted(folder.glob('*.json')):
            o=json.loads(path.read_text())['draw_origins'][0];pose=o[2]
            if pose not in needed or pose in mapping or o==[0,0,0,0]:continue
            im=sprite_canvas(path.with_suffix(''),{6});box=im.getbbox()
            if not box:continue
            im=im.crop(box);k=key(im)
            if k not in images:
                idx=len(poses);im.save(library/f'pose-{idx:03}.png');images[k]=idx
                poses.append(dict(id=idx,frame=int(path.stem),scenario=0,width=im.width,height=im.height,source_capture=str(path.with_suffix('')),source_original_pose=pose))
            idx=images[k];mapping[pose]=idx;anchors[f'{name}/{idx}']=dict(dx=box[0]-o[0],dy=box[1]-o[1])
            for suffix in ('.json','.vram','.oam','.cgram'):
                p=path.with_suffix(suffix);provenance[str(p.relative_to(ROOT))]=hashlib.sha256(p.read_bytes()).hexdigest()
        (library/'poses.json').write_text(json.dumps(poses,indent=2)+'\n')
        def entry(t,r):
            desc=ram[w(r,0x1c):][:16];boxes=[]
            for slot in range(4):
                n=desc[slot];p=w(r,0xd6+slot*2)+n*(28 if slot==3 else 4)
                boxes.append(list(struct.unpack('bbbB',ram[p:p+4])) if n else [0]*4)
            sh=[sum(1<<i for i,n in enumerate(desc[:4]) if n),boxes]
            if sh not in shapes:shapes.append(sh)
            raw=attacks[t]
            if raw not in raws:raws.append(raw)
            return [mapping[r[0x21]],shapes.index(sh),raws.index(raw),desc[11]]
        # Spin duration depends on strength; recovery animation is shared and
        # may be interrupted by landing. A light early activation captures it all.
        recovery=[entry(t,r) for t,r in selected if (t-2400)//150==0 and r[7]==4]
        falling=next(entry(t,r) for t,r in selected if (t-2400)//150==0 and r[7]==6)
        landing=next(entry(t,r) for t,r in selected if (t-2400)//150==0 and r[7]==8)
        for strength in range(3):
            seq=[entry(t,r) for t,r in selected if (t-2400)//150==strength and r[7]==2]+recovery
            first=len(frames)
            for e,g in itertools.groupby(seq):frames.append([len(list(g)),*e])
            frames.append([255,*falling]);profiles.append([first,len(frames)-first,*landing[:2]])
        late_folder=ROOT/f'build/reference-timing/air-{name}-late'
        late_rows=[(int(r[0]),bytes.fromhex(r[2])) for r in csv.reader((late_folder/'motion-steps.csv').open())]
        late_active={int(r[0]) for r in csv.reader((late_folder/'motion-frames.csv').open())}
        late_selected=[(t,r) for t,r in late_rows if r[6]==14 and r[0xb6]==6 and t in late_active]
        for path in late_folder.glob('*.csv'):
            provenance[str(path.relative_to(ROOT))]=hashlib.sha256(path.read_bytes()).hexdigest()
        for phase in range(36):
            seq=[(t,r) for t,r in (selected if phase<18 else late_selected) if (t-2400)//150==phase%18];prior=dict(rows if phase<18 else late_rows)[seq[0][0]-1]
            initial=seq[0][1];direction=(phase//3)%3;strength=phase%3
            n=6+(phase//9)*12;vy0=(1368,1344,1392)[direction];vx0=(0,597,-682)[direction]
            vy=vy0-60*n;vx=vx0+(0,-3,3)[direction]*n
            boost=w(ROM,0x1fb135+strength*2);vx+=boost if vx>=0 else -boost
            height=n*vy0-30*n*(n-1)
            assert vy==s(initial,0x34) and vx==s(initial,0x32)
            assert height==(w(prior,0x4c)-w(prior,12))*256-prior[11]
            landing_age=None
            for age,(t,r) in enumerate(seq,1):
                if age>1 and landing_age is None:
                    height+=vy;vy-=48
                    if height<=0:height=0;landing_age=age
                actual=(w(r,0x4c)-w(r,12))*256-r[11]
                # Source landing can spend one update in its terminal state
                # before changing to the landing animation; height is clamped.
                assert actual==height,(name,phase,age,actual,height)
                vectors.append([char,phase,age,height,vy,r[7],mapping[r[0x21]]])
            summary.append(dict(fighter=name,phase=phase,updates=len(seq),landing_age=landing_age))
        for path in (folder/'initial.wram',folder/'motion-steps.csv',folder/'motion-frames.csv',folder/'motion-code.csv',folder/'special-attacks.csv'):
            provenance[str(path.relative_to(ROOT))]=hashlib.sha256(path.read_bytes()).hexdigest()
    (OUT/'air-profiles.json').write_text(json.dumps(dict(shapes=shapes,frames=frames,profiles=profiles,attack_records=raws,summary=summary,trace_sha256=provenance),indent=2)+'\n')
    (OUT/'air-anchors.json').write_text(json.dumps(anchors,indent=2)+'\n')
    (OUT/'air-vectors.txt').write_text('\n'.join(' '.join(map(str,v)) for v in vectors)+'\n')
    count=len(json.loads((ROOT/'build/extracted/ryu/poses.json').read_text()))
    (ROOT/'fifo_display/pose_counts.h').write_text(f'#ifndef SFA2_POSE_COUNTS_H\n#define SFA2_POSE_COUNTS_H\n#define G_RYU_POSES {count}\n#define G_KEN_POSES {len(json.loads((ROOT/"build/extracted/ken/poses.json").read_text()))}\n#endif\n')
    print('Air profiles',len(profiles),'compressed entries',len(frames),'physics vectors',len(vectors))
if __name__=='__main__':main()
