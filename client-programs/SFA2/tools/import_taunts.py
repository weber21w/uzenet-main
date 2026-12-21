"""Retain executed original taunt timelines, shapes, artwork and input limits."""
import csv
import hashlib
import json
from pathlib import Path
import struct
from PIL import Image
from capture_missing_mechanics import ROOT, OUT, ROSTER
from export_special_impacts import impact
from graphics import sprite_canvas

def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()

def main():
    result = dict(schema=1, source_rom_sha256=sha(ROOT/'assets/Street Fighter Alpha 2 (USA).sfc'), fighters={})
    anchors_path=ROOT/'assets/resources/combat/mechanics-anchors.json'
    anchors=json.loads(anchors_path.read_text()) if anchors_path.exists() else {}
    for name,identity in ROSTER:
        folder=OUT/('taunt-'+name)
        raw=(folder/'frames.bin').read_bytes()
        assert len(raw)==5*600*576, name
        rows=[raw[i*576:(i+1)*576] for i in range(600)]
        first=126
        assert rows[first][4+5:4+7]==b'\0\x0e',name
        end=next(i for i in range(first+1,600) if rows[i][4+6]!=14)
        library=ROOT/f'assets/resources/fighters/{name}'
        poses=json.loads((library/'poses.json').read_text())
        known={p['source_original_pose']:p['id'] for p in poses if isinstance(p.get('source_original_pose'),int)}
        mapping={}
        for original in sorted({r[4+33] for r in rows[first:end]}):
            if original in known:
                mapping[original]=known[original]
                continue
            candidates=[p for p in folder.glob('art-*.json')
                        if json.loads(p.read_text())['draw_origins'][0][2]==original]
            assert candidates,(name,original,'Missing executed PPU artwork')
            p=min(candidates,key=lambda p:json.loads(p.read_text())['field'])
            origin=json.loads(p.read_text())['draw_origins'][0]
            image=sprite_canvas(p.with_suffix(''),{6});box=image.getbbox()
            assert box,(name,original,'No visible PPU pixels')
            image=image.crop(box);dx=box[0]-origin[0]
            if not origin[3]&64:
                image=image.transpose(Image.Transpose.FLIP_LEFT_RIGHT);dx=origin[0]-box[2]+1
            index=len(poses)
            assert index<256,(name,'Sequence pose ID budget')
            image.save(library/f'pose-{index:03}.png')
            poses.append(dict(id=index,frame=json.loads(p.read_text())['field'],scenario=0,
                              width=image.width,height=image.height,source_original_pose=original,
                              source_capture=str(p.with_suffix('').relative_to(ROOT)),purpose='original taunt'))
            anchors[f'{name}/{index}']=dict(dx=dx,dy=box[1]-origin[1])
            mapping[original]=index
        frames=[];combats=[];previous_x=0
        origin_x=int.from_bytes(rows[first][4+9:4+11],'little')
        for row in rows[first:end]:
            a=row[4:260];desc=row[516:532];boxes=row[532:548];attack=row[548:576]
            shape=[list(struct.unpack_from('<bbbB',boxes,j*4)) for j in range(4)]
            if not a[19]&64:
                for box in shape:box[0]=-box[0]
            values=impact(attack) if desc[3] else [0]*13
            combat=b''.join(struct.pack('<bbbB',*box) for box in shape)+bytes(
                [sum(1<<j for j in range(4) if desc[j])]+values[:8]+[values[12]]+values[8:12]+[desc[11]])
            assert len(combat)==31
            if combat.hex() not in combats:combats.append(combat.hex())
            x=round((int.from_bytes(a[9:11],'little')-origin_x)*25/32)
            lift=round((int.from_bytes(a[76:78],'little')-int.from_bytes(a[12:14],'little'))*5/7)
            flags=8 if desc[3] and attack[7]&128 else 4 if desc[3] and not(a[19]^attack[7])&64 else 0
            frames.append([mapping[a[33]],max(0,lift),x-previous_x,flags,combats.index(combat.hex())])
            previous_x=x
        # Every attack-input control must retain the same original taunt pose
        # and descriptor timeline: no invented normal-cancel opportunity.
        for case in range(1,5):
            for t in range(first,end):
                control=raw[(case*600+t)*576:(case*600+t+1)*576]
                assert control[4+6]==14 and control[4+33]==rows[t][4+33],(name,case,t)
                assert control[516:]==rows[t][516:],(name,case,t,'collision changed')
        repeats=[t for t in (300,420) if rows[t][4+6]==14]
        assert bool(repeats)==(name=='dan'),(name,repeats)
        cues=[]
        commands=list(csv.reader((folder/'commands.csv').open()))
        for row in commands:
            if row[0]=='combat' and row[2]=='c06309' and int(row[4],16)&255==0 and first<=int(row[1])<end:
                age=int(row[1])-first+1
                if age not in [c[0] for c in cues]:cues.append([age,13])
        assert len(cues)<=2,(name,cues)
        result['fighters'][name]=dict(original_id=identity,updates=end-first,frames=frames,combat=combats,
            voice_cues=cues,repeatable=name=='dan',original_poses=sorted(mapping),pose_mapping=mapping,
            input_cancel_controls=4,source_sha256={str(p.relative_to(ROOT)):sha(p)
                for p in [folder/'frames.bin',folder/'inputs.txt',folder/'plan.json',folder/'commands.csv']})
        (library/'poses.json').write_text(json.dumps(poses,indent=2)+'\n')
        print(name,end-first,'updates',len(combats),'collision records',len(cues),'voice cues',flush=True)
    anchors_path.write_text(json.dumps(anchors,indent=2)+'\n')
    (ROOT/'assets/resources/combat/taunts.json').write_text(json.dumps(result,indent=2)+'\n')

if __name__=='__main__':main()
