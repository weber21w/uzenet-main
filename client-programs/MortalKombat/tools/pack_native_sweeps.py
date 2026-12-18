"""Losslessly trim base poses and install measured sweep pixels in freed padding.

Pose IDs, gameplay timing, root positions and the packed sweep event stream stay
stable. Every base pose is verified against its original full-size canvases.
"""
import hashlib,json,re,struct
from pathlib import Path
import numpy as np

def encode(pixels):
    h,w=pixels.shape;result=bytearray()
    for image in (pixels,pixels[:,::-1]):result.extend(((image[:,::2]<<4)|image[:,1::2]).tobytes())
    for image in (pixels,pixels[:,::-1]):
        for row in image:
            x=np.flatnonzero(row);result.extend((int(x[0])&~1,(int(x[-1])+2)&~1) if len(x) else (0,0))
    return bytes(result)

def directory(out):
    m=json.loads((out/'assets.json').read_text());data=bytearray((out/'MK.DAT').read_bytes())
    address=m['packed_pose_directory'];poses=m['poses']+m['combat_poses']
    raw=b''.join(struct.pack('<IBbBb',p['offset'],p['width'],p['x_offset'],p.get('height',84),p.get('y_offset',0)) for p in poses)
    moved=m.get('native_sonya_moves')
    assert address+len(raw)<=m['packed_base_region'][1] or m.get('native_rush_timelines') or moved and any(a<=address and address+len(raw)<=z for a,z in moved['released'])
    data[address:address+len(raw)]=raw;(out/'MK.DAT').write_bytes(data)
    p=out/'combat_assets.h';header=p.read_text();header=re.sub(r'MK_COMBAT_BASE \d+','MK_COMBAT_BASE 0',header);header=re.sub(r'MK_POSE_DIRECTORY \d+UL',f'MK_POSE_DIRECTORY {address}UL',header);p.write_text(header)

def generate(out):
    out=Path(out);m=json.loads((out/'assets.json').read_text())
    if m.get('sprite_storage')=='unified-packed':directory(out);return
    assert m.get('recovery_storage')=='resident-packed','Install measured reaction tables before native sweep packing'
    original=(out/'MK.DAT').read_bytes();data=bytearray(original);base=len(m['poses']);combat=m['combat_poses'];art=json.loads((out/'sweep-recovery-art.json').read_text());layout=json.loads((out/'sweep-recovery-layout.json').read_text())
    assert base+len(combat)==art['base_pose_count']
    start=m['pose_offset'];limit=int(re.search(r'MK_BOUNDS_OFFSET (\d+)',(out/'assets.h').read_text())[1])+base*320
    assert limit==833856
    for p in combat:
        assert p['offset']+(p['width']+4)*p.get('height',84)<=start or p['offset']>=limit
    cursor=start;verified=0
    for pid,p in enumerate(m['poses']):
        offset=start+pid*3840;front=np.frombuffer(original[offset:offset+1920],np.uint8).reshape(80,24);front=np.stack((front>>4,front&15),-1).reshape(80,48)
        back=np.frombuffer(original[offset+1920:offset+3840],np.uint8).reshape(80,24);back=np.stack((back>>4,back&15),-1).reshape(80,48)
        assert np.array_equal(back,front[:,::-1])
        yy,xx=np.nonzero(front);left=int(xx.min())&~1;right=(int(xx.max())+2)&~1;top=int(yy.min());bottom=int(yy.max())+1
        trimmed=front[top:bottom,left:right].copy();payload=encode(trimmed);data[cursor:cursor+len(payload)]=payload
        for facing,old in enumerate((front,back)):
            canvas=np.zeros_like(old);x=48-right if facing else left;canvas[top:bottom,x:x+right-left]=trimmed[:,::-1] if facing else trimmed
            assert np.array_equal(canvas,old);verified+=canvas.size
        p.update(offset=cursor,width=right-left,height=bottom-top,x_offset=left,y_offset=top,source_crop_box=[left,top,right,bottom]);cursor+=len(payload)
    base_bytes=cursor-start
    # Existing sweep aliases were explicitly retired before their installation.
    # Add five unused IDs; reject any reference from a non-sweep timeline.
    outside=set()
    for key in ('ending_sequences','movement_sequences','movement_runtime_sequences','mechanics_sequences','strike_sequences','dizzy_sequences','close_sequences','directional_jump_sequences','recovery_sequences','punch_chain_sequences'):
        for f,group in enumerate(m.get(key,[])):
            for action,seq in enumerate(group):
                if key=='recovery_sequences' and action==2:continue
                if key=='mechanics_sequences' and (action in(0,2,5) or(f==0 and action==8)or(f in(2,6)and action==7)):continue
                outside.update(s[0] for s in seq)
    for rows in m['throw_rows']:outside.update(s[0] for s in rows)
    def flat(v):
        if isinstance(v,int):yield v
        elif isinstance(v,list):
            for x in v:yield from flat(x)
    for key in ('sequences','walk_sequences','slide_pose_ids','directional_kick_poses','recovery_floor_poses','recovery_rise_poses','directional_kick_startup_sequences'):
        outside.update(flat(m.get(key,[])))
    for group in m['combat_sequences']:outside.update(flat(group[2:]))
    aliases={p['pose'] for p in m['sweep_resident_aliases']};assert not aliases&outside
    extra=[i for i in (1003,1004,1005,1006,1007,1008,1009,1041,1042,1043,1044,1045,1046,1064,1065,1066,1067,1068,1069,1070,1071,1072,1073,1074,1075) if i not in outside]
    slots=sorted(aliases)+extra;assert len(set(slots))>=len(art['poses'])
    mapping={art['base_pose_count']+i:slots[i] for i in range(len(art['poses']))};native_bytes=0;records=[]
    for i,p in enumerate(art['poses']):
        q=dict(p);payload=bytes.fromhex(q.pop('payload'));assert len(payload)==(q['width']+4)*q['height'];q['offset']=cursor;pid=mapping[art['base_pose_count']+i]
        data[cursor:cursor+len(payload)]=payload;combat[pid-base]=q;records.append(dict(pose=pid,source_pose=art['base_pose_count']+i,offset=cursor,bytes=len(payload),sha256=hashlib.sha256(payload).hexdigest()));cursor+=len(payload);native_bytes+=len(payload)
    # Keep each previously measured duration, KO boundary and sound nibble.
    for f,case in enumerate(art['cases']):
        a=layout['tables']['addresses'][f][3];n=layout['tables']['lengths'][f][3];assert n==len(case['steps'])
        poses=[mapping.get(step[0],step[0]) for step in case['steps']];dictionary=list(dict.fromkeys(poses));assert len(dictionary)<=16
        struct.pack_into('<16H',data,a,*(dictionary+[0]*(16-len(dictionary))))
        for t,pid in enumerate(poses):data[a+32+t]=(data[a+32+t]&240)|dictionary.index(pid)
        seq=[[pid,1,0] for pid in poses];m['recovery_sequences'][f][2]=seq;layout['sweep_sequences'][f]=seq
    address=cursor;cursor+=8*(base+len(combat));assert cursor<=limit,(cursor,limit)
    m.update(sprite_storage='unified-packed',packed_pose_directory=address,packed_base_region=[start,limit],packed_base_bytes=base_bytes,native_sweep_records=records,sweep_resident_aliases=[],sweep_recovery_note='Measured native sweep pixels, timings and root positions',packed_unused_bytes=limit-cursor,packed_free_start=cursor)
    layout.update(exact_native_art=True,pose_matches=records)
    (out/'MK.DAT').write_bytes(data);(out/'assets.json').write_text(json.dumps(m,indent=2));(out/'sweep-recovery-layout.json').write_text(json.dumps(layout,indent=2));directory(out)
    report=dict(passed=True,base_pose_count=base,base_pixels_verified=verified,old_base_region_bytes=limit-start,new_base_image_bytes=base_bytes,native_sweep_pose_count=len(records),native_sweep_image_bytes=native_bytes,remaining_reserved_bytes=limit-cursor,all_bytes_outside_base_region_unchanged=False,original_mk_sha256=hashlib.sha256(original).hexdigest())
    (out/'native-sweep-storage-checks.json').write_text(json.dumps(report,indent=2));print(report)
if __name__=='__main__':generate(Path(__file__).resolve().parents[1]/'build/actors')
