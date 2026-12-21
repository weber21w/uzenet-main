"""Cue the original Zangief calls on the retained throw contact records.

Executed reference commands: SPD 0x1A on slam; Suplex 0x19 then 0x1A;
Final Atomic Buster has strength-specific 0x16/0x17 calls and a final 0x18.
Bits 0..4 retain all existing throw and super-freeze semantics.
"""
import json,struct,re
from pathlib import Path

def apply(blob):
    root=Path(__file__).resolve().parents[1]
    defines=(root/'assets/resources/combat/interactions-defines.h').read_text()
    base=int(re.search(r'COMMAND_GRAB_BANK (\d+)',defines)[1])
    records=json.loads((root/'assets/resources/combat/command-grab-source.json').read_text())
    poses=json.loads((root/'assets/resources/fighters/zangief/poses.json').read_text())
    result=bytearray(blob)
    for identity,name in [(9,'birdie'),(15,'sakura')]:
        start=struct.unpack_from('<H',blob,identity*15)[0]
        count=struct.unpack_from('<H',blob,identity*15+10)[0]
        for age in range(count):
            at=start+age*8
            # Retained strike calls; Sakura's final launch is distinct.
            if blob[at+7]:result[at+6]|=(4 if identity==9 else 6 if age==268 else 5)<<5
    for record in records:
        move=record['move']
        if record['fighter'] not in ('zangief','birdie') or (record['fighter']=='zangief' and not (30<=move<36 or 42<=move<45)):
            continue
        profile=base+record['profile']
        start=struct.unpack_from('<H',blob,profile)[0]
        count=struct.unpack_from('<H',blob,profile+10)[0]
        if record['fighter']=='birdie':
            birdie=json.loads((root/'assets/resources/fighters/birdie/poses.json').read_text())
            frames=[blob[base+start+a*8:base+start+(a+1)*8] for a in range(count)]
            cues={}
            if 36<=move<39:
                # Executed commands 0x17 and 0x18: one update into the
                # first and second pose-112 holds, before either damage event.
                cues={46:2,113:3}
            elif 39<=move<42:
                cues={a:4 for a,f in enumerate(frames) if f[7]}
                last=max(a for a,f in enumerate(frames) if birdie[f[0]]['source_original_pose']==116 and (a==0 or f[0]!=frames[a-1][0]))
                cues[last+6]=4
            elif 45<=move<51:
                # Revenger shares the chain source. Calls occur in the
                # original throw holds, not on acquisition or on a whiff.
                level=(move-45)%3
                cues={31:4}
                if level==0:cues[93]=4
                elif level==1:cues.update({83:2,144:3})
                else:cues.update({91:4,133:2,194:3})
            for age,cue in cues.items():
                assert 0<=age<count
                at=base+start+age*8;assert result[at+6]>>5 in (0,cue)
                result[at+6]=(result[at+6]&31)|(cue<<5)
            continue
        atomic=0
        for age in range(count):
            offset=base+start+age*8
            frame=blob[offset:offset+8]
            assert frame[6]<32
            pose=poses[frame[0]]['source_original_pose'] if frame[7] else -1
            cue=0
            if 30<=move<33 and pose==76:
                cue=1
            elif 33<=move<36:
                cue=5 if pose==116 else 1 if pose==99 else 0
            elif 42<=move<45:
                if pose==116:
                    if move!=42:cue=2+atomic if move==44 else 0 if atomic==0 else 3
                    atomic+=1
                elif pose==76:
                    later=any(blob[base+start+t*8+7] for t in range(age+1,count))
                    cue=5 if later else 4
            # Original level 1 speaks at acquisition and near the end of
            # its first landing hold. Level 2 speaks during its first flight.
            if move==42 and age in (0,56):cue=2 if age==0 else 3
            if move==43 and age==28:cue=2
            assert cue<=5
            result[offset+6]|=cue<<5
    return bytes(result)
