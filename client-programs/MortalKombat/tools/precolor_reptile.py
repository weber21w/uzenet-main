"""Precolor the opponent-only Reptile bank, sharing boss SPI storage."""
import json,hashlib
import re
import struct
from pathlib import Path
import numpy as np


def generate(out):
    out = Path(out)
    meta = json.loads((out/'assets.json').read_text())
    boss = json.loads((out/'bosses.json').read_text())
    header = (out/'boss_assets.h').read_text()
    def constant(name):
        return int(re.search(r'#define '+name+r' (\d+)UL', header)[1])
    source = (out/'MK.DAT').read_bytes()
    images=bytearray(source);inline=[]
    existing={r['pose']:r for r in meta.get('reptile_inline_records',[])}
    cursor=meta.get('packed_free_start',0)
    free=[list(s) for s in meta.get('packed_free_spans',[])]
    bank = (out/'BOSSES.DAT').read_bytes()
    masks = constant('MK_REPTILE_MASKS')-boss['base']
    count = (constant('MK_BOSS_SEQUENCES')-constant('MK_REPTILE_MASKS'))//4
    poses = meta['poses']+meta['combat_poses']
    blob = bytearray(len(poses)*4)
    records = []
    shared = {}
    aliases=[]
    for pid in range(len(poses)):
        mask = struct.unpack_from('<I', bank, masks+pid*4)[0] if pid<count else 0
        p = poses[pid]
        if p['fighter']!='scorpion':continue
        if 'reptile_alias' in p:
            aliases.append((pid,p['reptile_alias'],p));continue
        recovery=p.get('reptile_shades') if p['fighter']=='scorpion' else None
        if not mask and not recovery:
            continue
        unified=meta.get('sprite_storage')=='unified-packed'
        width,height = (48,80) if pid<len(meta['poses']) and not unified else (p['width'],p.get('height',84))
        address = meta['pose_offset']+pid*3840 if pid<len(meta['poses']) and not unified else p['offset']
        mask_width,mask_height=(48,80) if pid<len(meta['poses']) and unified else (width,height)
        stride = (mask_width+3)//4
        if recovery:
            shades=np.frombuffer(bytes.fromhex(recovery),np.uint8).reshape(height,width)
        else:
            packed = np.frombuffer(bank[mask-boss['base']:mask-boss['base']+mask_height*stride],np.uint8).reshape(mask_height,stride)
            shades = np.stack([(packed>>s)&3 for s in (6,4,2,0)],axis=-1).reshape(mask_height,stride*4)[:,:mask_width]
            if pid<len(meta['poses']) and unified:
                left,top,right,bottom=p['source_crop_box'];shades=shades[top:bottom,left:right]
        colored=bytearray()
        for facing in range(2):
            n=width*height//2
            data=source;start=address
            if meta.get('punch_extra',{}).get('slot',2**32)<=address:
                data=(out/'PUNCH_EXTRA.DAT').read_bytes();start-=meta['punch_extra']['slot']
            raw=np.frombuffer(data[start+facing*n:start+(facing+1)*n],np.uint8).reshape(height,width//2)
            pixels=np.stack((raw>>4,raw&15),axis=-1).reshape(height,width)
            tint=shades[:,::-1] if facing else shades
            tint=np.where(pixels,tint,0)
            result=np.where(tint,np.array([0,13,9,14],np.uint8)[tint],pixels)
            assert np.array_equal(result==0,pixels==0)
            assert np.array_equal(result[tint==0],pixels[tint==0])
            colored.extend(((result[:,::2]<<4)|result[:,1::2]).tobytes())
        key=(width,height,bytes(colored))
        if key in shared:target=shared[key]
        elif p.get('action') in ('native-diagonal-recovery','native-slide-recovery'):
            # Retain new green frames in freed combat storage, below audio.
            previous=existing.get(pid)
            if previous:
                assert previous['bytes']==len(colored)
                target=previous['offset']
            elif free:
                span=min((s for s in free if s[1]-s[0]>=len(colored)),key=lambda s:s[1]-s[0],default=None)
                assert span is not None,('inline Reptile space',len(colored))
                target=span[0];span[0]+=len(colored)
            else:target=cursor;cursor+=len(colored)
            assert meta['packed_base_region'][0]<=target<target+len(colored)<=meta['packed_base_region'][1]
            assert target+len(colored)<=meta['packed_pose_directory'] or target>=meta['packed_pose_directory']+len(poses)*8
            images[target:target+len(colored)]=colored
            inline.append(dict(pose=pid,offset=target,bytes=len(colored),sha256=hashlib.sha256(colored).hexdigest()))
            shared[key]=target
        else:
            target=boss['base']+len(blob);shared[key]=target;blob.extend(colored)
        struct.pack_into('<I',blob,pid*4,target)
        records.append(dict(pose=pid,address=target,width=width,height=height))
    for pid,source,p in aliases:
        target=struct.unpack_from('<I',blob,source*4)[0];assert target
        struct.pack_into('<I',blob,pid*4,target);records.append(dict(pose=pid,address=target,width=p['width'],height=p.get('height',84)))
    records.sort(key=lambda p:p['pose'])
    banner=boss['base']+len(blob)
    start=constant('MK_BOSS_BANNERS')-boss['base']+2*1536
    blob.extend(bank[start:start+1536])
    assert boss['base']+len(blob)<=boss['limit']
    if 'punch_extra' in meta:assert boss['base']+len(blob)<=meta['punch_extra']['slot']
    if inline:
        meta.update(reptile_inline_records=inline,packed_free_start=cursor,packed_unused_bytes=meta['packed_base_region'][1]-cursor)
        if free:
            free=[s for s in free if s[0]<s[1]]
            meta.update(packed_free_spans=free,packed_free_start=next((a for a,z in free if z==meta['packed_base_region'][1]),meta['packed_base_region'][1]),packed_unused_bytes=sum(z-a for a,z in free))
        (out/'MK.DAT').write_bytes(images)
        (out/'assets.json').write_text(json.dumps(meta,indent=2))
    (out/'REPTILE.DAT').write_bytes(blob)
    (out/'reptile_assets.h').write_text(f'#define MK_REPTILE_BYTES {len(blob)}UL\n#define MK_REPTILE_DIRECTORY {boss["base"]}UL\n#define MK_REPTILE_BANNER {banner}UL\n')
    (out/'reptile.json').write_text(json.dumps(dict(base=boss['base'],bytes=len(blob),limit=boss['limit'],poses=records,banner=banner,opponent_only=True),indent=2))
    return bytes(blob)
