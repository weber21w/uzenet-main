"""Provisional animation descriptors; no original game timing/collision data."""
import json, struct
from fighter_art import anchor as fighter_anchor
from pathlib import Path

def generate(out):
    meta=json.loads((out/'assets.json').read_text())
    records=[]; bounds=[]
    anchors=json.loads((Path(__file__).resolve().parents[1]/'assets/resources/combat/normal-anchors.json').read_text())
    anchors.update(json.loads((Path(__file__).resolve().parents[1]/'assets/resources/combat/motion-anchors.json').read_text()))
    anchors.update(json.loads((Path(__file__).resolve().parents[1]/'assets/resources/combat/air-anchors.json').read_text()))
    anchors.update(json.loads((Path(__file__).resolve().parents[1]/'assets/resources/combat/idle-anchors.json').read_text()))
    anchors.update(json.loads((Path(__file__).resolve().parents[1]/'assets/resources/combat/reaction-anchors.json').read_text()))
    extra=Path(__file__).resolve().parents[1]/'assets/resources/combat/super-anchors.json'
    if extra.exists():anchors.update(json.loads(extra.read_text()))
    extra=Path(__file__).resolve().parents[1]/'assets/resources/combat/mechanics-anchors.json'
    if extra.exists():anchors.update(json.loads(extra.read_text()))
    anchors.update(json.loads((Path(__file__).resolve().parents[1]/'assets/resources/combat/presentation-anchors.json').read_text()))
    for f in json.loads((Path(__file__).resolve().parents[1]/'assets/fighters.json').read_text()):
        if f.get('sequence'):anchors.update(json.loads((Path(__file__).resolve().parents[1]/f"assets/resources/combat/{f['sequence']}-anchors.json").read_text()))
    anchors.update(json.loads((Path(__file__).resolve().parents[1]/'assets/resources/combat/interaction-anchors.json').read_text()))
    extra=Path(__file__).resolve().parents[1]/'assets/resources/combat/alpha-anchors.json'
    if extra.exists():anchors.update(json.loads(extra.read_text()))
    ryu_count=sum(not r['fighter'] and not r['flipped'] for r in meta['pose_library'])
    def add(image, index, duration=1, next_id=None, action=4, lift=0, dx=0):
        address=image['offset']; w=image['width']; h=image['height']
        # Explicit byte layout, independent of host/AVR structure alignment.
        key=json.loads((Path(__file__).resolve().parents[1]/'assets/fighters.json').read_text())[image.get('fighter',0)]['name'].lower().replace(' ','-')+'/'+str(image.get('pose'))
        name,pose=key.rsplit('/',1)
        anchor=fighter_anchor(name,int(pose) if pose!='None' else -1,anchors.get(key))
        draw_x=w//2+round(anchor['dx']*25/32) if anchor else 0
        draw_y=h-4+round(anchor['dy']*meta['height']*5/896) if anchor else 0
        raw=address.to_bytes(3,'little')+struct.pack('<BBbbBHBB',w,h,draw_x,draw_y-lift,duration,
            len(records) if next_id is None else next_id,128|action,0)
        raw+=bytes(16)+struct.pack('<Hbb',65535,dx,0)
        assert len(raw)==32 and address+w*h<=meta['pose_directory_offset']
        records.append(raw);bounds.append(index)
    for fighter in range(2):
        for step in range(32):
            pose=0;lift=0;action=0
            if step<8:
                index=fighter*8+(step%4)*2
                image=dict(meta['sprites'][index],width=32,height=meta['sprite_height'])
            else:
                if step<13:
                    action=1;pose=([0,16,17,16,0] if fighter else [0,6,7,6,0])[step-8]
                elif step<18:
                    action=2;pose=([0,20,21,20,0] if fighter else [0,10,11,10,0])[step-13]
                elif step<30:
                    action=3;t=step-18;rise=min(t,11-t)
                    lift=rise*(11-rise)*meta['height']//192
                    pose=4 if t in (0,11) else (14 if fighter else 33)
                    if 4<=t<=7:pose=50 if fighter else 40
                else:action=4
                index=16+((ryu_count if fighter else 0)+pose)*2
                image=meta['pose_library'][index-16]
            add(image,index,next_id=fighter*32+(step+1)%32,action=action,lift=lift,
                dx=2 if step<8 or 18<=step<30 else 0)
    # Every captured library pose is addressable, even outside the demo script.
    for i,image in enumerate(meta['pose_library'][::2]):
        mirror=meta['pose_library'][i*2+1]
        assert mirror['offset']==image['offset']+image['width']*image['height']//2, (
            'Facing pair must be contiguous',image['fighter'],image['pose'])
        add(image,16+i*2)
    wire=b''.join(r[:11]+r[30:31]+struct.pack('<H',meta['row_bounds_indices'][n]) for r,n in zip(records,bounds))
    address=(out/'WALK.DAT').stat().st_size
    with (out/'WALK.DAT').open('ab') as f:f.write(wire)
    (out/'frames.inc').write_text(f'#define FRAME_TABLE_OFFSET {address}UL\n')
    meta.update(frame_table_offset=address,frame_record_bytes=14,frame_records=len(records))
    (out/'assets.json').write_text(json.dumps(meta,indent=2))
    (out/'frames.json').write_text(json.dumps(dict(record_bytes=32,record_count=len(records),
        linked_record_bytes=14,descriptor_bytes=14*len(records),bounds_index_bytes=2*len(bounds),
        timing='Authored one-tick demo steps; not extracted SNES timing.',
        collision='Unset: zero box counts; attack ID 65535.',records=[list(r) for r in records]),indent=2))
