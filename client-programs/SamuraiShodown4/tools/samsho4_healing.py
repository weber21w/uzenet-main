"""Down+button healing and exposed recovery frames from executed MVS scripts."""
import json,struct
from functools import lru_cache
import numpy as np
from samsho4_combat import FRAME_BYTES,action,clip,long,trace,word

def green_pixels(rgba):
    """Reserve the unused SS4 color 15 for the original life-up lettering."""
    rgb=rgba[:,:,:3].astype(np.int16)
    return (rgba[:,:,3]!=0)&(rgb[:,:,1]>rgb[:,:,0]+32)&(rgb[:,:,1]>rgb[:,:,2]+32)

@lru_cache(maxsize=1)
def effect_fields(directory,neo):
    from samsho4_visuals import artwork,scene
    rows=trace(directory,1)[1];by_tick={t:b for t,h,a,b in rows};result=[]
    for case,tick,child in struct.iter_unpack('<HH256s',(directory/'healing.bin').read_bytes()):
        raw=np.fromfile(directory/f'healing-{tick:03d}.bin',dtype='<u2');actor=by_tick[tick]
        native,pivot,floor=scene(neo,raw,actor,side=2)
        image=neo.render(raw,transparent=True,overscan=True,native_chains=native,include_palettes={0x43})
        bbox=image.getbbox()
        if not bbox:result.append(None);continue
        art,dx,dy=artwork((image,image),bbox,pivot,floor,False)
        result.append((art,dx,dy))
    assert result and len(result)<128
    return result


def add_healing(exp,directory,name):
    from build_samsho4 import ROSTER
    from samsho4_visuals import add_art
    if not hasattr(exp,'heal_lookup'):
        exp.heal_lookup=[];exp.turn_lookup=[];exp.heal_report={};exp.heal_fx=[]
    identity=[n for n,_ in ROSTER].index(name);base=exp.profiles[identity][0]
    # Keep the turn animation separate: the ROM chooses it from live facing
    # after a recovery ends, rather than always replaying a captured cross-up.
    turn=None
    for side,proofs in enumerate(exp.recovery_report[name]):
        for proof in proofs:
            if not proof['turn_events']:continue
            age=proof['turn_events'][0];first,count=exp.clips[base+proof['clip']]
            number=0;elapsed=0
            while elapsed<age:elapsed+=exp.frames[(first+number)*FRAME_BYTES];number+=1
            assert elapsed==age
            records=exp.frames[(first+number)*FRAME_BYTES:(first+count)*FRAME_BYTES]
            if turn is None:
                turn=exp.add_records([bytes((1,))+records[i+1:i+FRAME_BYTES] for i in range(0,len(records),FRAME_BYTES) for _ in range(records[i])])
            exp.clips[base+proof['clip']]=(first,number)
            proof['source_full_fields']=proof['fields'];proof['fields']=age;proof['source_turn_events']=proof['turn_events'];proof['turn_events']=[]
            for key in ('poses','durations','heights','dx'):proof[key]=proof[key][:number]
            proof['velocity_16_16']=proof['velocity_16_16'][:age]
    assert turn is not None,name
    exp.turn_lookup.append(turn)
    old=exp.direct_directory;stable=getattr(exp,'stable_body_palette',False);exp.stable_body_palette=True
    lookup=[];proofs=[]
    for side,folder in enumerate(('normal','alternate')):
        exp.direct_directory=directory/folder/name;rows=trace(exp.direct_directory,1)[1];state=0x2e9 if side else 0x2e7
        start=next(t for t,h,a,b in rows if action(b)==state);fields=clip(rows,2,{state},start)
        origin=word(next(b for t,h,a,b in rows if t==start-1),0x2e,True)
        entry=exp.add(fields,side=2,max_dx=127,origin=origin,events={i:128 for i in range(len(fields))});lookup.append(entry)
        first,count=exp.clips[exp.clip_base+entry];records=exp.frames[first*FRAME_BYTES:(first+count)*FRAME_BYTES]
        heals=[r[0] for o,r in zip(rows,rows[1:]) if r[1]>o[1]]
        assert heals,name
        proofs.append(dict(clip=entry,state=state,start=start,fields=len(fields),heal_fields=heals,poses=[struct.unpack_from('<H',records,n+1)[0] for n in range(0,len(records),FRAME_BYTES)],durations=list(records[::FRAME_BYTES]),heights=list(records[3::FRAME_BYTES]),dx=[struct.unpack_from('<b',records,n+4)[0] for n in range(0,len(records),FRAME_BYTES)]))
    points=[]
    for item in effect_fields(directory/'normal/haohmaru',exp.neo):
        if item is None:points.append((65535,65535,0,0));continue
        art,dx,dy=item;normal=add_art(exp,art)
        mirrored=add_art(exp,(*art[:3],tuple(v[:,::-1].copy() for v in art[3])))
        points.append((normal,mirrored,dx,dy))
    exp.heal_lookup.append(lookup);exp.heal_report[name]=proofs;exp.heal_fx.append(points)
    exp.direct_directory=old;exp.stable_body_palette=stable
