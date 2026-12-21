"""Development importer for new SNES throw/grab traces.

Normal builds use assets/resources/combat/interactions.bin through
export_interactions.py; this recovery helper is not a build dependency.
"""
import json,struct
from pathlib import Path
from prepare_interactions import ROOT as R,ROSTER,word

def generate(out,address):
    roster=json.loads((R/'assets/fighters.json').read_text())
    src=json.loads((R/'build/recovered-combat/interaction-source.json').read_text())
    maps=json.loads((R/'build/recovered-combat/interaction-pose-map.json').read_text())
    tech_profile=15*len(roster)
    blob=bytearray(tech_profile+15);report={}
    for index,fighter in enumerate(roster+[roster[2]]):
        name=fighter.get('key',fighter['name'].lower());mapping={int(k):v for k,v in maps[name].items()};s=src[name]
        label=name+('-tech' if index==len(roster) else '')
        raw=(R/f'build/reference-timing/throw-{label}/interaction-steps.bin').read_bytes()
        rows=[raw[n+4:n+8196] for n in range(0,len(raw),8196)]
        rows=[r for r in rows if r[0x705]==4]
        face=bool(rows[0][0x713]&64);sign=1 if face else -1
        rows=[r for r in rows if r[0x707]]
        assert rows and len(rows)<65536,(name,len(rows))
        oldx=word(rows[0],0x709);oldhp=144;frames=[];release=None
        for r in rows:
            a=r[0x700:0x800];b=r[0x980:0xa80];x=word(a,9)
            grabbed=b[5]==6
            flags=int(grabbed)|(2 if bool(a[19]&64)!=face else 0)|(4 if bool(b[19]&64)!=face else 0)|(8 if b[19]&128 else 0)
            victim=src['ryu']['victim_poses']
            pose=victim.index(b[33]) if grabbed and b[33] in victim else 255
            assert pose!=255 or not grabbed or b[33] in (0,1,2,8,9),(name,b[33])
            hp=word(b,62);damage=max(0,oldhp-hp);oldhp=hp
            victim_x=round((word(b,9)-x)*sign*25/32)
            if release is not None:victim_x=max(-128,min(127,victim_x)) # No longer attached to the thrower.
            frames.append(struct.pack('<BbBbbBBB',mapping[a[33]],round((x-oldx)*sign*25/32),max(0,round((word(a,76)-word(a,12))*5/7)),victim_x,max(-128,min(127,round((word(b,76)-word(b,12))*5/7))),pose,flags,damage))
            oldx=x
            if not grabbed and release is None:release=b
        assert release is not None,(name,'throw never released victim')
        frameoff=len(blob);blob.extend(b''.join(frames))
        dizzyoff=len(blob)
        for e in s['dizzy']:blob.extend(bytes([mapping[e[2]]])*e[0])
        period=len(blob)-dizzyoff;assert 0<period<256
        victimoff=len(blob);blob.extend(bytes(mapping[p] for p in s['victim_poses']))
        vx,vy=struct.unpack_from('<hh',release,50);vx*=sign
        struct.pack_into('<HHHhhHBBB',blob,index*15,frameoff,dizzyoff,victimoff,vx,vy,len(frames),period,s['threshold'],4)
        report[label]=dict(updates=len(frames),damage=sum(f[-1] for f in frames),dizzy_period=period,threshold=s['threshold'],launch=[vx,vy],tech_window=4)
    from export_command_grabs import append
    assert len(blob)<65536
    commands=bytearray();directory,records=append(commands,out);assert len(commands)<65536,len(commands)
    command_base=len(blob);blob.extend(commands)
    defines=f'#define SAGAT_TECH_PROFILE {tech_profile}\n#define COMMAND_GRAB_DIRECTORY {directory}\n#define COMMAND_GRAB_RECORDS {records}\n#define COMMAND_GRAB_BANK {command_base}UL\n'
    (out/'interaction_assets.h').write_text(f'#define INTERACTION_OFFSET {address}UL\n'+defines)
    (R/'fifo_display/interaction_data.h').write_text('#ifndef __AVR__\n'+defines+'static const uint8_t interaction_data[]={'+','.join(map(str,blob))+'};\n#endif\n')
    (out/'interaction-source.json').write_text(json.dumps(report,indent=2))
    return blob
