"""Sonya's MKSTAT leg grab, using the existing controlled/throw record ABIs."""
import struct
from source_combat import check_executable,script
from source_throws import frames,MATCH,FLIGHT,DAMAGE


def verify(executable):
    base=check_executable(executable)
    def word(a):return struct.unpack_from('<I',executable,a-base+2048)[0]
    expected={0x80097b3c:0x80077440,0x8002b8c8:0x34050088,
        0x8002b8d8:0x34060088,0x8002b904:0x34020506,
        0x8002b90c:0x34020600,0x8002cf80:0x34040009,
        0x8007748c:0x34040002,0x80077494:0x34050003,
        0x8007749c:0x34040001,0x800774f4:0x34040010,
        0x80077534:0x34040018,0x800775a4:0x34050036,
        0x800775e8:0x34060003,0x800775f8:0x34070005,
        0x80077600:0x34040004,0x80077618:0x34040005,
        0x80077674:0x34040005,0x8007767c:0x34040005,
        0x800776f0:0x34040023}
    for a,v in expected.items():assert word(a)==v,(hex(a),hex(word(a)),hex(v))
    return dict(entry='0x80077440',predicate='0x8002b8bc',stationary=9,
        required_buttons=0x88,direction='Down',rejected_actions=[0x506,0x600],
        animation=65,victim_animation=54,source='MKSTAT stat_do_leg_throw/post_leg_sleep/r_leg_slammed; MKANI double_next_a9; MKUTIL shake2',
        damage_authority='UMK3 C uses35 or8 when p_hit>3. Supplied MK3 executable always requests35.',
        instructions={hex(a):hex(v) for a,v in expected.items()})


def owner(fighter):
    intro=script(fighter,65,0,1);assert len(intro)==7
    fields=[]
    def append(p,count,dx=0,active=False):
        for n in range(count):fields.append(dict(pose=p,dx=dx if n==0 else 0,active=active and n==0))
    for n,(p,_,dx,flip) in enumerate(intro):
        assert not flip and dx%8==0
        append(p,2 if n<3 else 1,dx//8)
    startup=list(fields);assert len(startup)==10
    retract=script(fighter,65,1,5)+script(fighter,65,2,5)
    assert all(not dx and not f for _,_,dx,f in retract)
    append(intro[-1][0],16,active=True)
    for p,t,_,_ in retract:append(p,t)
    miss=list(fields);fields=[]
    append(intro[-1][0],24)
    for p,t,_,_ in retract:append(p,t)
    block=list(fields);fields=[]
    paired=script(fighter,65,1,4)
    append(paired[0][0],30)
    for p,t,dx,flip in paired[1:]:
        assert not dx and not flip;append(p,t)
    release=len(fields)
    for p,t,dx,flip in script(fighter,65,2,5):
        assert not dx and not flip;append(p,t)
    assert (len(miss),len(block),release,len(fields))==(61,59,46,56)
    return dict(contact=10,programs=[miss,block,list(fields)],release=release,owner_end=len(fields))


def victim(attacker,target,owner_program):
    """Integer ANI_OFFSET_XY matches preserve the victim's fractional roots.

    X offsets remain in the victim's own facing coordinates. Y-only shake
    events must not repeat an X match after the shared stage edge clamp.
    The flight starts on the victim's own release visit, independently.
    """
    poses,_=frames(target,54,0);assert len(poses)==5 and all(o is not None for _,_,o in poses)
    rows=[]
    def append(p,flip,x,y,count,flags):
        rows.append([p,flip,x,y,flags]);rows.extend([[p,flip,x,y,0] for _ in range(count-1)])
    p,flip,(x,y)=poses[0];y+=target.ground-attacker.ground
    for cycle in range(5):
        append(p,flip,x,y+3,3,MATCH|(64 if cycle else 0))
        append(p,flip,x,y,3,MATCH|64)
    for p,flip,(x,y) in poses[1:]:append(p,flip,x,y+target.ground-attacker.ground,4,MATCH)
    release=len(rows);assert release==owner_program['release']
    floor=script(target,30,1,1);pictures=[p for p,_,_,_ in floor]
    y=0;vy=-0x51999;flight=[];motion=[]
    while True:
        n=len(flight);vy+=0x6ccc;y+=vy
        p=pictures[0 if n==0 else min(1+(n-1)//4,len(pictures)-1)]
        flight.append([p,0,0,y//65536,FLIGHT|(DAMAGE if n==0 else 0)])
        motion.append(y&65535)
        if y//65536>=0:break
        assert n<100
    land=release+len(flight)
    for p,t,dx,flip in script(target,30,1,3):
        assert not dx and not flip;flight.extend([[p,0,0,0,0] for _ in range(t)]);motion.extend([0]*t)
    flight.extend([flight[-1][:] for _ in range(4)]);motion.extend([0]*4)
    getup=release+len(flight)
    for p,t,dx,flip in script(target,33,0,4):
        assert not dx and not flip;flight.extend([[p,0,0,0,0] for _ in range(t)]);motion.extend([0]*t)
    flight=flight[:-2];motion=motion[:-2]
    held=len(rows);rows.extend(flight);fractions=[0]*held+motion
    assert len(rows)<255
    return dict(stream=rows,fractions=fractions,release=release,owner_end=owner_program['owner_end'],
        land=land,getup=getup,victim_end=len(rows),length=len(rows),damage=35,velocity=0x26666,
        flight=dict(vx=0x26666,vy=-0x51999,gravity=0x6ccc,rate=4),
        initial_damage=1,protected_by_existing_flags=True)


def programs(fighters):
    a=fighters[2];verify(a.executable);o=owner(a)
    return dict(owner=o,targets=[victim(a,t,o) for t in fighters],
        poses=list(dict.fromkeys(r['pose'] for p in o['programs'] for r in p)))


def export(out,data,fighters,maps,allocate,zoom=None):
    """Use the same sixteen-byte owner and thirteen-byte victim SPI records.

    Each kind-14 owner (Sonya's leg grab, Stryker's baton toss in
    source_zoom) has one block, named by his own-table column 15
    (PSX_OWN_PAIRED), which names its owner rules: the strike and the eight
    victim rules lie just before them (PSX_PAIRED_STRIKE, _TARGETS). A hit
    loads rule 3+age, so Sonya's only contact age (10) names her hit too."""
    import json
    from source_geometry import strike_geometry
    actor=maps[2];rules=[]
    for program in data['owner']['programs']:
        records=[]
        for r in program:
            collision=actor[r['pose']]|(0x4000 if r['dx'] else 0)
            assert not r['dx'] or r['dx']==9
            records.append(struct.pack('<HihHhHH',actor[r['pose']]|(0x1000 if r['active'] else 0),0,0,0,0,0,collision))
        records.append(struct.pack('<HihHhHH',0x8000|actor[program[-1]['pose']],0,0,0,0,0,0))
        rules.append((allocate(b''.join(records)),len(records),0,0,65))
    assert len(rules)==3 and data['owner']['contact']==10
    rules+=[rules[2]]*(3+data['owner']['contact']-len(rules)+1)
    targets=[];hit=data['owner']['programs'][2]
    for j,t in enumerate(data['targets']):
        records=[]
        for n,(r,fraction) in enumerate(zip(t['stream'],t['fractions'])):
            p,flip,x,y,flags=r;owner_pose=hit[min(n,len(hit)-1)]['pose']
            records.append(struct.pack('<HHihHB',actor[owner_pose],maps[j][p]|flip<<15,x*65536,y,fraction,flags))
        address=allocate(b''.join(records))
        targets.append((address,t['velocity'],t['owner_end'],t['land'],t['getup'],t['victim_end'],t['length'],35,t['release']))
    # RX0d is wait_forever until the paired takeover supersedes it.
    strike_record=struct.pack('<hhb7B',*strike_geometry((115,34,72,77),2,13,0),0,0)
    def block(strike_record,targets,rules):
        assert len(strike_record)==12 and len(targets)==8
        return allocate(strike_record+b''.join(struct.pack('<II7B',*r) for r in targets)+b''.join(struct.pack('<IBBBB',*r) for r in rules))
    base=block(strike_record,targets,rules)
    strike,target_directory,directory=base,base+12,base+132
    zoom_base=0
    if zoom:
        import source_zoom
        zoom_rules,zoom_targets,zoom_strike=source_zoom.export(zoom,maps,allocate)
        zoom_base=block(zoom_strike,zoom_targets,zoom_rules)
    lines=[f'#define PSX_LEG_RULES {directory}UL',f'#define PSX_LEG_TARGETS {target_directory}UL',f'#define PSX_LEG_STRIKE {strike}UL',
        '#define PSX_PAIRED_STRIKE (-132)','#define PSX_PAIRED_TARGETS (-120)']
    if zoom:
        lines+=[f'#define PSX_ZOOM_CARRY {source_zoom.CARRY}',f'#define PSX_ZOOM_PAST {source_zoom.PAST}',f'#define PSX_ZOOM_EDGE {source_zoom.EDGE}',
            f'#define PSX_ZOOM_BACK {source_zoom.BLOCK_BACK}',f'#define PSX_ZOOM_NO_IMPACT {source_zoom.NO_IMPACT}']
    (out/'psx_leg_assets.h').write_text('#pragma once\n'+'\n'.join(lines)+'\n')
    report=dict(verify(fighters[2].executable),owner=data['owner'],targets=data['targets'],
        rules=rules,target_rules=targets,rule_directory=directory,target_directory=target_directory,strike=strike,
        owner_pose_ids={str(p):actor[p] for p in data['poses']},
        victim_pose_ids=[{str(p):maps[j][p] for p,_,_,_,_ in t['stream']} for j,t in enumerate(data['targets'])])
    (out/'legs.json').write_text(json.dumps(report,indent=2)+'\n')
    if zoom:
        zoom_report=dict(zoom['report'],rules=zoom_rules,target_rules=zoom_targets,block=zoom_base,rule_directory=zoom_base+132,
            target_directory=zoom_base+12,strike=zoom_base,carry=source_zoom.CARRY,
            owner={k:v for k,v in zoom['owner'].items() if k!='carries'},carry_lengths=[len(c) for c in zoom['owner']['carries']],
            targets=zoom['targets'],owner_pose_ids={str(p):maps[6][p] for p in zoom['poses']},
            victim_pose_ids=[{str(r[0]):maps[j][r[0]] for r in t['stream'] if r[0]!=source_zoom.KEEP} for j,t in enumerate(zoom['targets'])])
        (out/'zoom.json').write_text(json.dumps(zoom_report,indent=2)+'\n')
    return base+132,zoom_base and zoom_base+132
