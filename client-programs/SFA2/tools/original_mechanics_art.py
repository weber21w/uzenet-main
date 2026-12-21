"""Append verified original PPU art without renumbering existing pose IDs."""
import json
import hashlib
from pathlib import Path
from PIL import Image
from graphics import sprite_canvas

ROOT=Path(__file__).resolve().parents[1]

def retain_poses(name, originals, folders, mapping=None):
    library=ROOT/f'assets/resources/fighters/{name}'
    path=library/'poses.json'
    poses=json.loads(path.read_text())
    known={p['source_original_pose']:p['id'] for p in poses if isinstance(p.get('source_original_pose'),int)}
    if mapping:
        for original,index in mapping.items():
            assert 0<=index<len(poses),(name,original,index)
            known.setdefault(int(original),index)
    def image_key(image):
        return image.size,hashlib.sha256(image.tobytes()).digest()
    images={image_key(Image.open(library/f'pose-{p["id"]:03}.png').convert('RGBA')):p['id'] for p in reversed(poses)}
    anchor_path=ROOT/'assets/resources/combat/mechanics-anchors.json'
    anchors=json.loads(anchor_path.read_text()) if anchor_path.exists() else {}
    for original in sorted(set(originals)-known.keys()):
        candidates=[]
        for folder in folders:
            for p in folder.glob('art-*.json'):
                m=json.loads(p.read_text())
                if m['draw_origins'][0][2]==original:candidates.append((p,m))
        assert candidates,(name,original,'Missing original PPU pose')
        p,m=candidates[0];origin=m['draw_origins'][0]
        image=sprite_canvas(p.with_suffix(''),{6});box=image.getbbox()
        assert box,(name,original,'Invisible original pose')
        image=image.crop(box);dx=box[0]-origin[0]
        if not origin[3]&64:
            image=image.transpose(Image.Transpose.FLIP_LEFT_RIGHT);dx=origin[0]-box[2]+1
        key=image_key(image)
        if key in images:
            index=images[key]
        else:
            index=len(poses)
            assert index<256,(name,index)
            image.save(library/f'pose-{index:03}.png')
            poses.append(dict(id=index,frame=m['field'],scenario=0,width=image.width,height=image.height,
                              source_original_pose=original,source_capture=str(p.with_suffix('').relative_to(ROOT)),
                              purpose='original missing mechanic'))
            anchors[f'{name}/{index}']=dict(dx=dx,dy=box[1]-origin[1])
            images[key]=index
        known[original]=index
    path.write_text(json.dumps(poses,indent=2)+'\n')
    anchor_path.write_text(json.dumps(anchors,indent=2)+'\n')
    return {original:known[original] for original in originals}
