"""Paired Slash push/pull streams observed while executing the arcade ROM."""
import json,struct
from pathlib import Path
from samsho4_combat import FRAME_BYTES,action,clip,trace,word


def add_guard_breaks(exp,directory,name):
    if not hasattr(exp,'guard_lookup'):
        exp.guard_lookup=[];exp.guard_timing=[];exp.guard_report={}
        exp.guard_ranges=json.loads(Path(__file__).with_name('samsho4_guard_ranges.json').read_text())['ranges']
    old=exp.direct_directory;stable=getattr(exp,'stable_body_palette',False)
    exp.stable_body_palette=True;exp.direct_directory=directory/name
    data=trace(exp.direct_directory,3);lookup=[];reports=[]
    for kind in range(5):
        case=3 if kind==0 else 1 if kind in (1,3) else 2
        folder=directory/name;rows=data[case]
        if name=='hanzo' and kind==0:
            folder=directory.parent/'guard-extra-fixed/hanzo-whiff';rows=trace(folder,1)[1];case=1
        exp.direct_directory=folder
        side=1 if kind<3 else 2
        states={0x51} if kind==0 else {0x53} if kind==1 else {0x57} if kind==2 else {0xe4,0xe6} if kind==3 else {0xe8,0xea,0x61}
        start=next(t for t,_,a,b in rows if t>=33 and action(a if side==1 else b) in states)
        fields=clip(rows,side,states,start);first_row=next(i for i,r in enumerate(rows) if r[0]==start)
        events={};deltas=[];source=[];steps={}
        if side==2:
            for line in (folder/'motion.txt').read_text().splitlines():
                c,t,state,pc,_,_,_,d1,_=line.split()
                if int(c)!=case or pc!='4c7de':continue
                value=int(d1,16);value=value-(1<<32) if value&(1<<31) else value
                key=int(t)+1;steps[key]=steps.get(key,0)+value
        fraction=word(rows[first_row-1][3],0x30)
        for age,actor in enumerate(fields):
            tick=start+age;state=action(actor)
            if side==1:dx=0
            elif state in (0xe4,0xe8):
                events[age]=64
                dx=word(actor,0x2e,True)-word(rows[first_row+age][2],0x2e,True)
                fraction=word(actor,0x30)
            else:
                total=fraction+steps.get(tick,0);dx=total>>16;fraction=total&65535
                if state in (0xe6,0x61) and (age==0 or action(fields[age-1])!=state):events[age]=16
            deltas.append(dx);source.append(dict(tick=tick,state=state,x=word(actor,0x2e,True),face=bool(actor[15]&2)))
        entry=exp.add(fields,side=side,max_dx=127,events=events,deltas=deltas);lookup.append(entry)
        first,count=exp.clips[exp.clip_base+entry];records=exp.frames[first*FRAME_BYTES:(first+count)*FRAME_BYTES]
        reports.append(dict(kind=kind,case=case,clip=entry,start=start,fields=len(fields),source=source,
            poses=[struct.unpack_from('<H',records,n+1)[0] for n in range(0,len(records),FRAME_BYTES)],durations=list(records[::FRAME_BYTES]),heights=list(records[3::FRAME_BYTES]),
            dx=[struct.unpack_from('<b',records,n+4)[0] for n in range(0,len(records),FRAME_BYTES)],flags=list(records[5::FRAME_BYTES])))
    success=data[1];begin=next(t for t,_,a,b in success if t>=33 and action(a)==0x51)
    contact=next(t for t,_,a,b in success if t>=begin and action(a)==0x53)
    assert all(h==252 for t,h,a,b in success),'Guard break must deal no damage'
    exp.guard_timing.append(contact-begin);exp.guard_lookup.append(lookup);exp.guard_report[name]=reports
    exp.direct_directory=old;exp.stable_body_palette=stable
