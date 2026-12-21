"""Executed grounded pursuits and each defender's prone hurt/recovery script."""
import json,struct
from samsho4_combat import action,clip,long,word,FRAME_BYTES

def add_down_attack(exp,directory,name):
    from samsho4_combat import trace
    if not hasattr(exp,'down_attack_lookup'):
        exp.down_attack_lookup=[];exp.down_hurt=[];exp.down_hurt_age=[];exp.down_attack_report={}
    old=exp.direct_directory;stable=getattr(exp,'stable_body_palette',False)
    exp.direct_directory=directory;exp.stable_body_palette=True
    data=trace(directory,4);whiff=data[1];near=data[2]
    start=next(t for t,h,a,b in whiff if action(a)==0x289)
    fields=clip(whiff,1,{0x289},start)
    attack=exp.add(fields,max_dx=127)
    hits=[r for o,r in zip(near,near[1:]) if r[1]<o[1]];assert len(hits)==1,(name,'ground pursuit contacts')
    hp_tick,_,actor,_=hits[0];pointer=long(actor,0x4e)
    pause=sum(action(a)==0x289 and long(a,0x4e)==pointer for t,h,a,b in near)-sum(long(a,0x4e)==pointer for a in fields)
    assert 0<pause<=48,(name,pause)
    raws=[int(v,16) for c,pc,v,p,target in (line.split() for line in (directory/'damage.txt').read_text().splitlines()) if c=='2' and pc=='44f0e' and target=='108612']
    assert len(raws)==1,(name,raws)
    exp.down_attack_lookup.append([attack,pause]);reactions=[];ages=[];proof=[]
    for side,case in enumerate((2,3)):
        rows=data[case];hit=next(r for o,r in zip(rows,rows[1:]) if r[1]<o[1]);tick=hit[0]
        initial=0x28d if side else 0x28b
        begin=tick-1 if action(next(r[3] for r in rows if r[0]==tick-1))==initial else tick
        down_start=next(t for t,h,a,b in rows if action(b)==(0x67 if side else 0x65))
        early=next(t for t,h,a,b in rows if t>=begin and long(b,0)==0x4dc44)-1
        late=next(t for t,h,a,b in rows if t>early and long(b,0)==0x4f868)
        source=clip(rows,2,{initial,0x69,0x6f},begin)
        events={t-begin:64|(16 if side else 0)|(8 if t>=late else 0) for t in range(early,next(t for t,h,a,b in rows if t>late and action(b) in (0x69,0x6f)))}
        entry=exp.add(source,side=2,max_dx=127,events=events,deltas=[0]*len(source));reactions.append(entry);ages.append(begin-down_start)
        first,count=exp.clips[exp.clip_base+entry];records=exp.frames[first*FRAME_BYTES:(first+count)*FRAME_BYTES]
        hold=[r for r in range(count) if records[r*FRAME_BYTES+5]&72==72]
        assert len(hold)==1,(name,side,'Prone wait must be one adjustable record',hold)
        proof.append(dict(case=case,clip=entry,start=begin,original_down_start=down_start,original_down_age=begin-down_start,early_start=early,late_start=late,fields=len(source),late_hold_record=hold[0],late_hold_fields=records[hold[0]*FRAME_BYTES],damage=252-hit[1],poses=[struct.unpack_from('<H',records,n+1)[0] for n in range(0,len(records),FRAME_BYTES)],durations=list(records[::FRAME_BYTES]),heights=list(records[3::FRAME_BYTES]),dx=[struct.unpack_from('<b',records,n+4)[0] for n in range(0,len(records),FRAME_BYTES)]))
    exp.down_hurt.append(reactions);exp.down_hurt_age.append(ages)
    first,count=exp.clips[exp.clip_base+attack];records=exp.frames[first*FRAME_BYTES:(first+count)*FRAME_BYTES]
    exp.down_attack_report[name]=dict(clip=attack,state=0x289,start=start,fields=len(fields),raw=raws[0],pause=pause,damage=252-hits[0][1],command='Down-forward, then A/B/C within the ROM input window',maximum_distance=word(exp.p1,0x5ad46),buffer_fields=20,reactions=proof,poses=[struct.unpack_from('<H',records,n+1)[0] for n in range(0,len(records),FRAME_BYTES)],durations=list(records[::FRAME_BYTES]),heights=list(records[3::FRAME_BYTES]),dx=[struct.unpack_from('<b',records,n+4)[0] for n in range(0,len(records),FRAME_BYTES)])
    exp.direct_directory=old;exp.stable_body_palette=stable

def export_down_sound(directory,roster,encode_events,out):
    from samsho4_sound import samples
    from samsho4_combat import trace
    refs=json.loads((out/'down-attack-reference.json').read_text());payload=bytearray();locations={};result={};delays=[];miss_delays=[]
    for name,_ in roster:
        folder=directory/'down-attacks'/name;calls=samples(folder/'sound.txt',400);rows=trace(folder,4);proof=refs[name]
        owners=[]
        for line in (folder/'sound-owners.txt').read_text().splitlines():
            field,actor,address,value,mask=line.split();elapsed=int(field)-2500
            if elapsed>=0 and int(value,16)&255:owners.append((elapsed//400+1,elapsed%400,int(value,16)&255,int(actor,16)))
        def caster(case,event):
            t,command,begin,end=event
            matching=[r for r in owners if r[0]==case and r[2]==command and 0<=t-r[1]<=3]
            return bool(matching and min(matching,key=lambda r:t-r[1])[3]==0x103c00)
        start=proof['start'];end=start+proof['fields']
        cast=[e for e in calls[1] if start-1<=e[0]<end and caster(1,e)]
        hit=next(r for a,r in zip(rows[2],rows[2][1:]) if r[1]<a[1])[0]-1
        # Some actors add a miss-only thud. Preserve the ROM's conditional cue.
        common={(c,s,e) for t,c,s,e in calls[2] if caster(2,(t,c,s,e))}
        miss=[e for e in cast if e[0]>hit and e[1:] not in common]
        cast=[e for e in cast if e not in miss];assert cast,(name,'Missing pursuit cast sound')
        phases=[(cast,max(start,cast[0][0]))]
        for case in (2,3):
            contact=next(r for a,r in zip(rows[case],rows[case][1:]) if r[1]<a[1])[0]-1
            events=[e for e in calls[case] if contact-1<=e[0]<=contact+10 and not caster(case,e)]
            assert events,(name,case,'Missing pursuit impact/hurt sound')
            phases.append((events,contact))
        phases.append((miss,miss[0][0] if miss else 0))
        cues=[]
        for events,first in phases:
            if not events:cues.append(None);continue
            encoded=encode_events(tuple((max(0,t-first),begin,finish) for t,c,begin,finish in events))
            if encoded not in locations:locations[encoded]=len(payload);payload.extend(encoded)
            cues.append(dict(offset=locations[encoded],bytes=len(encoded),events=[dict(tick=max(0,t-first),command=c,start=begin,end=finish) for t,c,begin,finish in events]))
        delays.append(phases[0][1]-start);miss_delays.append(phases[3][1]-start if miss else 255);result[name]=cues
    (out/'down-sound.bin').write_bytes(payload)
    return result,delays,miss_delays
