"""Export measured zero-extra-update QCF/DP and jump profiles, plus parser vectors."""
import csv,hashlib,json,struct
from collections import Counter,defaultdict
import numpy as np
from pathlib import Path
from PIL import Image
from graphics import sprite_canvas
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/recovered-combat'
ROM=(ROOT/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes()
def word(r,p):return int.from_bytes(r[p:p+2],'little')
def key(im):
    a=np.array(im);mask=a[:,:,3]>0
    return (im.size,mask.tobytes(),a[mask,:3].tobytes())
def main():
    vectors=[];provenance={};profiles=[];records=[];shapes=[];anchors={};report=[];pose_evidence={};attack_records=[]
    for char,name in enumerate(('ryu','ken')):
        folder=ROOT/f'build/reference-timing/motions-{name}'
        ram=(folder/'initial.wram').read_bytes()
        for path in folder.glob('*.csv'):provenance[str(path.relative_to(ROOT))]=hashlib.sha256(path.read_bytes()).hexdigest()
        for row in csv.reader((folder/'motion-gates.csv').open()):
            assert len(row)==8,row
            tick,table,direction,events,before,timeout,result,after=row
            b=bytes.fromhex(before);a=bytes.fromhex(after)
            assert b[0]in(0,2,4) and a[0]in(0,2,4)
            vectors.append([int(table)==0xf170,int(direction),int(events)>>8,b[1]//2,b[4],int(timeout),int(result)!=0,a[1]//2,a[4]])
        library=ROOT/f'build/extracted/{name}';poses=json.loads((library/'poses.json').read_text());mapping={}
        steps=list(csv.reader((folder/'motion-steps.csv').open()))
        special_folder=ROOT/f'build/reference-timing/specials-{name}-0'
        for path in [folder/'initial.wram',special_folder/'initial.wram',*special_folder.glob('*.csv')]:
            provenance[str(path.relative_to(ROOT))]=hashlib.sha256(path.read_bytes()).hexdigest()
        special_steps=list(csv.reader((special_folder/'motion-steps.csv').open()))
        special_active={int(r[0]) for r in csv.reader((special_folder/'motion-frames.csv').open())}
        live_attacks={int(r[0]):r[2] for r in csv.reader((special_folder/'special-attacks.csv').open())}
        for row in csv.reader((special_folder/'motion-gates.csv').open()):
            tick,table,direction,events,before,timeout,result,after=row
            if int(table)!=0xf168:continue
            b=bytes.fromhex(before);a=bytes.fromhex(after)
            vectors.append([2,int(direction),int(events)>>12,b[1]//2,b[4],int(timeout),int(result)!=0,a[1]//2,a[4]])

        needed={bytes.fromhex(r[2])[0x21] for r in steps if (int(r[0])-2400)//150 in (0,1,2,6,7,8,18,19,20) and bytes.fromhex(r[2])[6] in (6,14)}
        needed.update(bytes.fromhex(r[2])[0x21] for r in special_steps if (int(r[0])-2400)//150 in (15,16,17) and bytes.fromhex(r[2])[6]==14)
        images={key(Image.open(library/f'pose-{p["id"]:03}.png').convert('RGBA')):p['id'] for p in reversed(poses)}
        original_anchors=json.loads((OUT/'normal-anchors.json').read_text())
        paths=sorted((ROOT/f'build/reference-timing/motion-visual-{name}').glob('*.json'))+sorted(special_folder.glob('*.json'))
        candidates=defaultdict(Counter);examples={}
        # Draw requests can precede the OAM/tile transfer. Select the modal
        # settled image, not the first field bearing a new logical pose ID.
        previous=None
        for path in paths:
            o=json.loads(path.read_text())['draw_origins'][0]
            stable=o[2:]==previous;previous=o[2:]
            if o[2] not in needed or o[3]!=64 or not stable:continue
            im=sprite_canvas(path.with_suffix(''),{6});box=im.getbbox()
            if not box:continue
            k=key(im.crop(box));candidates[o[2]][k]+=1;examples[(o[2],k)]=path
        chosen=[examples[(p,c.most_common(1)[0][0])] for p,c in candidates.items()]
        for path in chosen+paths:
            origin=json.loads(path.read_text())['draw_origins'][0];pose=origin[2]
            # Old captures and the first restored field can precede any draw hook.
            if int(path.stem)<2400 or origin==[0,0,0,0]:continue
            if pose not in needed or pose in mapping:continue
            source=path.with_suffix('');im=sprite_canvas(source,{6});bbox=im.getbbox()
            if not bbox:continue
            im=im.crop(bbox);image_key=key(im)
            if image_key in images:idx=images[image_key]
            else:
                idx=len(poses);im.save(library/f'pose-{idx:03}.png');images[image_key]=idx
                poses.append(dict(id=idx,frame=int(path.stem),scenario=0,width=im.width,height=im.height,source_capture=str(source),source_original_pose=pose))
                (library/'poses.json').write_text(json.dumps(poses,indent=2)+'\n')
            anchor=dict(dx=bbox[0]-origin[0],dy=bbox[1]-origin[1])
            key_name=f'{name}/{idx}'
            if key_name in original_anchors:
                assert original_anchors[key_name]==anchor,(key_name,original_anchors[key_name],anchor)
            anchors[key_name]=anchor;mapping[pose]=(idx,source)
            pose_evidence[f'{name}/{pose}']=dict(library_pose=idx,anchor=anchor,capture=str(source.relative_to(ROOT)))
            for suffix in ('.json','.vram','.oam','.cgram'):
                evidence=source.with_suffix(suffix)
                provenance[str(evidence.relative_to(ROOT))]=hashlib.sha256(evidence.read_bytes()).hexdigest()
        for phase in (0,1,2,6,7,8,18,19,20,15,16,17):
            selected_rows=[r for r in (special_steps if phase in (15,16,17) else steps) if 2400+phase*150<=int(r[0])<2550+phase*150 and (phase not in (15,16,17) or int(r[0]) in special_active) and bytes.fromhex(r[2])[6]==(6 if phase>=18 else 14)]
            selected=[bytes.fromhex(r[2]) for r in selected_rows]
            assert selected and len(selected)<128
            # Profiles describe post-update snapshots. Their final terminal pose
            # is followed by the original idle transition on the next update.
            first=len(records);prev_x=0;spawn=None
            origin=word(selected[0],9)
            for age,r in enumerate(selected,1):
                pose=r[0x21];assert pose in mapping,(name,phase,pose)
                idx,source=mapping[pose]
                desc=ram[word(r,0x1c):word(r,0x1c)+16];boxes=[]
                for slot in range(4):
                    n=desc[slot];ptr=word(r,0xd6+slot*2)+n*(28 if slot==3 else 4)
                    boxes.append(list(struct.unpack('bbbB',ram[ptr:ptr+4])) if n else [0,0,0,0])
                shape=[sum(1<<s for s in range(4) if desc[s]),boxes]
                if shape not in shapes:shapes.append(shape)
                x=round((word(r,9)-origin)*25/32);dx=x-prev_x;prev_x=x
                lift=round((word(r,0x4c)-word(r,12))*5/7);assert 0<=lift<128
                flags=(1 if r[0x30] else 0)|(((word(r,0x4c)-word(r,12))*5-lift*7+3)<<2)
                if phase<3 and r[0x86] and spawn is None:spawn=age;flags|=2
                records.append([idx,lift,dx,shapes.index(shape),flags])
                ap=word(r,0xdc)+desc[3]*28
                attack_records.append(live_attacks[int(selected_rows[age-1][0])] if phase<18 else (ram[ap:ap+28].hex() if desc[3] else ''))
            profiles.append([first,len(selected)])
            report.append(dict(fighter=name,phase=phase,frames=len(selected),spawn_age=spawn,max_lift=max(r[1] for r in records[first:]),source_origin=origin))
    # Every direction advance draws from this original random timeout table.
    timeouts=list(ROM[0x1ff2e2:0x1ff302]);assert min(timeouts)==10 and max(timeouts)==17
    header=['/* Generated by tools/export_motion_profiles.py from original CPU traces. */','#ifndef SFA2_MOTION_DATA_H','#define SFA2_MOTION_DATA_H','#include "normal_moves.h"',
      'typedef struct {uint16_t first;uint8_t count;} MotionProfile;',
      'typedef struct {uint8_t pose,lift;int8_t dx;uint8_t shape,flags;} MotionFrame;']
    for ctype,name,rows in [('uint8_t','motion_timeouts',timeouts),('MotionProfile','motion_profiles',profiles),('MotionFrame','motion_frames',records)]:
        header.append(f'static const {ctype} {name}[{len(rows)}] NORMAL_STORAGE={{'+','.join('{'+','.join(map(str,r))+'}' if isinstance(r,list) else str(r) for r in rows)+'};')
    header.append(f'static const NormalShape motion_shapes[{len(shapes)}] NORMAL_STORAGE={{'+','.join('{{'+','.join('{'+','.join(map(str,b))+'}' for b in boxes)+'},'+str(m)+'}' for m,boxes in shapes)+'};')
    header.append('#endif')
    (ROOT/'fifo_display/motion_data.h').write_text('\n'.join(header)+'\n')
    count=len(json.loads((ROOT/'build/extracted/ryu/poses.json').read_text()))
    (ROOT/'fifo_display/pose_counts.h').write_text(f'#ifndef SFA2_POSE_COUNTS_H\n#define SFA2_POSE_COUNTS_H\n#define G_RYU_POSES {count}\n#define G_KEN_POSES {len(json.loads((ROOT/"build/extracted/ken/poses.json").read_text()))}\n#endif\n')
    (OUT/'motion-vectors.txt').write_text('\n'.join(' '.join(str(int(v)) for v in row) for row in vectors)+'\n')
    (OUT/'motion-profiles.json').write_text(json.dumps(dict(profiles=profiles,frames=records,shapes=shapes,summary=report,attack_records=attack_records),indent=2)+'\n')
    (OUT/'motion-anchors.json').write_text(json.dumps(anchors,indent=2)+'\n')
    (OUT/'motion-pose-mapping.json').write_text(json.dumps(pose_evidence,indent=2)+'\n')
    (OUT/'motion-recovery.json').write_text(json.dumps(dict(passed=True,gate_vectors=len(vectors),profiles=report,trace_sha256=provenance,rom_sha256=hashlib.sha256(ROM).hexdigest(),limitations=['Independent deterministic random stream; original timeout table, not original global RNG sequencing.','QCF/DP/QCB and ordinary jumps; air Tatsumaki, other specials and custom-combo modifiers not imported.','Special impact recovery is tracked separately in special-recovery.json; profiles exclude contact pause and arena constraints.']),indent=2)+'\n')
    print('Parser vectors:',len(vectors),'profile frames:',len(records),'shapes:',len(shapes));print(report)
if __name__=='__main__':main()
