"""Executed quick-rise and forward/back recovery clips for both downed sides."""
import json,struct
from samsho4_combat import action,clip,long,trace,word,FRAME_BYTES

def mark_retained_down_sides(exp,captures):
    """Recover orientation metadata absent from pre-recovery checkpoints."""
    from build_samsho4 import ROSTER
    from samsho4_special_commands import DIRECT,direct_cases
    report=[];offset=0
    for fighter,(name,_) in enumerate(ROSTER):
        targets=[]
        if name in DIRECT:
            cases=trace(captures/'specials'/name,len(direct_cases(name)))
            for index,(move,button,_) in enumerate(DIRECT[name]):
                key=move+'_'+button;proof=exp.direct_report[name][key]
                if any(action(b)==0x67 for _,_,a,b in cases[proof['near_case']]):
                    row=exp.direct[offset+index]
                    reactions=json.loads(row[3].replace('{','[').replace('}',']'))
                    targets.extend((key,c) for n,c in enumerate(reactions) if row[4]&(1<<n))
            offset+=len(DIRECT[name])
        cases=trace(captures/'system-actions'/name,12)
        for key,proof in exp.system_report[name].items():
            if any(action(b)==0x67 for _,_,a,b in cases[proof['near_case']]):
                targets.extend((key,c) for n,c in enumerate(proof['reactions']) if proof['fall_mask']&(1<<n))
        rising={c for attacks in exp.rising_reactions[fighter] for phases in attacks for c in phases}
        for key,local in targets:
            assert local not in rising,(name,key,'Reaction also used for a face-up rise')
            first,count=exp.clips[exp.profiles[fighter][0]+local];marked=0
            for n in range(first,first+count):
                if exp.frames[n*FRAME_BYTES+5]&64:
                    exp.frames[n*FRAME_BYTES+5]|=16;marked+=1
            records=exp.frames[first*FRAME_BYTES:(first+count)*FRAME_BYTES]
            report.append(dict(fighter=name,move=key,clip=local,down_records=marked,missing_reaction_tail=not marked,arcade_down_state=0x67,getup_poses=sorted({struct.unpack_from('<H',records,n+1)[0] for n in range(0,len(records),FRAME_BYTES) if records[n+5]&128})))
    return report

def add_recoveries(exp,directory,name):
    if not hasattr(exp,'recovery_lookup'):exp.recovery_lookup=[];exp.recovery_report={};exp.down_lookup=[];exp.recovery_timing=[]
    old=exp.direct_directory;lookup=[];report=[];down_clips=[];timing=[]
    stable=getattr(exp,'stable_body_palette',False);exp.stable_body_palette=True
    for orientation,(folder,states,down_state) in enumerate(((directory/'normal'/name,(0x69,0x6b,0x6d),0x65),(directory/'alternate'/name,(0x6f,0x71,0x73),0x67))):
        exp.direct_directory=folder;data=trace(folder,4);entries=[];details=[]
        motion_folder=directory/('motion_alternate' if orientation else 'motion_normal')/name
        motion_rows=trace(motion_folder,4);steps={}
        for line in (motion_folder/'motion.txt').read_text().splitlines():
            case,tick,state,pc,old_x,new_x,mask,d1,d3=line.split()
            if pc!='4c7de':continue
            value=int(d1,16);value=value-(1<<32) if value&(1<<31) else value
            key=(int(case),int(tick)+1);steps[key]=steps.get(key,0)+value
        roll_rows=data[3]
        roll_down=next(t for t,_,_,v in roll_rows if t>70 and action(v)==down_state)
        early=next(t for t,_,_,v in roll_rows if t>=roll_down and action(v)==states[1])-roll_down-1
        for choice,state in enumerate((*states,down_state)):
            case=choice+2 if choice<3 else 1;rows=data[case]
            down=next(t for t,_,_,v in rows if t>70 and action(v)==down_state)
            start=next(t for t,_,_,v in rows if t>=down and action(v)==state)
            fields=clip(rows,2,{state,0x61,0x1c}|({states[0]} if choice==3 else set()),start)
            if choice<3:assert start-down==(early+3 if choice==0 else early+1),(name,orientation,choice,down,start)
            events={i:16 for i,a in enumerate(fields) if action(a)==0x61 and (i==0 or action(fields[i-1])!=0x61)}
            turns=[i for i,a in enumerate(fields[1:],1) if bool(a[0xf]&2)!=bool(fields[i-1][0xf]&2)]
            assert all(i in events for i in turns),(name,'Unexpected recovery turn')
            number=next(i for i,r in enumerate(rows) if r[3] is fields[0]);origin=word(rows[number-1][3],0x2e,True)
            sampled=[r[3] for r in motion_rows[case] if start<=r[0]<start+len(fields)]
            assert sampled==fields,(name,orientation,choice,'Motion replay differs')
            fraction=word(rows[number-1][3],0x30);deltas=[];velocity=[]
            for age in range(len(fields)):
                step=steps.get((case,start+age),0);velocity.append(step)
                total=fraction+step;deltas.append(total>>16);fraction=total&65535
            entry=exp.add(fields,side=2,max_dx=127,origin=origin,events=events,deltas=deltas);entries.append(entry) if choice<3 else down_clips.append(entry)
            first,count=exp.clips[exp.clip_base+entry];records=exp.frames[first*FRAME_BYTES:(first+count)*FRAME_BYTES]
            details.append(dict(clip=entry,case=case,state=state,down_state=down_state,down=down,start=start,minimum_age=start-down,early_check_age=early,late_check_age=early+2,last_check_age=early+61,fields=len(fields),captured_distance=word(fields[-1],0x2e,True)-origin,intrinsic_distance=sum(deltas),motion_pc='0x4c7da add.l d1,$2e(a4)',velocity_16_16=velocity,turn_events=list(events),poses=[struct.unpack_from('<H',records,n+1)[0] for n in range(0,len(records),FRAME_BYTES)],durations=list(records[::FRAME_BYTES]),heights=list(records[3::FRAME_BYTES]),dx=[struct.unpack_from('<b',records,n+4)[0] for n in range(0,len(records),FRAME_BYTES)]))
        lookup.append(entries);report.append(details);timing.append(early)
    exp.recovery_lookup.append(lookup);exp.down_lookup.append(down_clips);exp.recovery_timing.append(timing);exp.recovery_report[name]=report;exp.direct_directory=old
    exp.stable_body_palette=stable

def repair_ground_reactions(exp,captures,name):
    """Restore Resshinzan's delayed launch before its face-down recovery."""
    if not hasattr(exp,'reaction_repairs'):exp.reaction_repairs={}
    if name!='haohmaru':return
    stable=getattr(exp,'stable_body_palette',False);exp.stable_body_palette=True
    from samsho4_special_commands import DIRECT
    folder=captures/'reaction-repairs'/name;old=exp.direct_directory;exp.direct_directory=folder
    cases=trace(folder,3);steps={}
    for line in (folder/'motion.txt').read_text().splitlines():
        case,tick,state,pc,_,_,_,d1,_=line.split()
        if pc!='4c7de':continue
        value=int(d1,16);value=value-(1<<32) if value&(1<<31) else value
        steps[(int(case),int(tick)+1)]=value
    reports=[]
    for case,button in enumerate('ABC',1):
        rows=cases[case];key='resshinzan_'+button
        hits=[r for o,r in zip(rows,rows[1:]) if r[1]<o[1]]
        assert len(hits)==3 and 252-hits[-1][1]==exp.direct_report[name][key]['damage'],(key,'Contacts changed')
        direct=next(i for i,(move,b,_) in enumerate(DIRECT[name]) if move=='resshinzan' and b==button)
        row=list(exp.direct[direct]);reactions=json.loads(row[3].replace('{','[').replace('}',']'))
        phases=[]
        for phase,hit in enumerate(hits):
            start=hit[0];end=hits[phase+1][0] if phase+1<len(hits) else 400
            fields=clip([r for r in rows if r[0]<end],2,{action(hit[3]),0xda,0x67,0x6f},start)
            if phase==len(hits)-1:
                assert {0xda,0x67,0x6f}<={action(a) for a in fields},(key,'Incomplete launch')
            number=next(i for i,r in enumerate(rows) if r[3] is fields[0]);previous=rows[number-1][3]
            origin=word(previous,0x2e,True);fraction=word(previous,0x30);deltas=[];velocity=[]
            for age,actor in enumerate(fields):
                step=steps.get((case,start+age),0);velocity.append(step)
                if action(actor)==0xda:
                    total=fraction+step;dx=total>>16;fraction=total&65535
                else:
                    dx=word(actor,0x2e,True)-word(previous,0x2e,True);fraction=word(actor,0x30)
                deltas.append(dx);previous=actor
            entry=exp.add(fields,side=2,max_dx=127,origin=origin,deltas=deltas);reactions[phase]=entry
            first,count=exp.clips[exp.clip_base+entry];records=exp.frames[first*FRAME_BYTES:(first+count)*FRAME_BYTES]
            phases.append(dict(clip=entry,start=start,fields=len(fields),actions=sorted({action(a) for a in fields}),velocity_16_16=velocity,
                poses=[struct.unpack_from('<H',records,n+1)[0] for n in range(0,len(records),FRAME_BYTES)],durations=list(records[::FRAME_BYTES]),heights=list(records[3::FRAME_BYTES]),
                dx=[struct.unpack_from('<b',records,n+4)[0] for n in range(0,len(records),FRAME_BYTES)],flags=list(records[5::FRAME_BYTES])))
        row[3]='{'+','.join(map(str,reactions))+'}';exp.direct[direct]=tuple(row)
        reports.append(dict(move=key,case=case,damage=252-hits[-1][1],phases=phases))
    exp.reaction_repairs[name]=reports;exp.direct_directory=old
    exp.stable_body_palette=stable
