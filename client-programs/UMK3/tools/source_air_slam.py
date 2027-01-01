"""MKSLAM Kano air throw: shared retail art and UMK3 process behavior.

UMK3 moved ANIM_AFB_KANO from53 to61; the supplied MK3 heap still uses53.
The native integer/fraction split, held-pair writes and independent release
wakes are modeled before adding the reused engine's world bounds/repell.
"""
import hashlib,struct
from pathlib import Path
from source_combat import check_executable,script
from source_throws import frames

SOURCE=Path(__file__).resolve().parents[1]/'build/reference/umk3/src'
GRAVITY=0x6ccc


def verify(exe):
    base=check_executable(exe)
    def word(a):return struct.unpack_from('<I',exe,a-base+2048)[0]
    checks={0x80097828:0x80072660,0x8007267c:0x34060035,
        0x80072680:0x0c01cfe4,0x80072688:0x0c00a3bc,
        0x80072690:0x0c0147fe,0x80072698:0x0c009c80,
        0x8007269c:0x34040008,0x800726a0:0x0c014638,
        0x800726a4:0x34040002,0x800726b0:0x0c01cf59,
        0x800726bc:0x3404000a,0x800726cc:0x34c64666,
        0x800726d8:0x34076ccc,0x800726e0:0x34020fff,
        0x800726ec:0x0c00b750,0x800726f4:0x0c00bb2b,
        0x80072720:0x34a5cccc,0x80072728:0x34c68ccc,
        0x80072734:0x34076ccc,0x8007273c:0x34120004,
        0x80072760:0x0c00b750,0x80072778:0x34040010,
        0x8007278c:0x34a56666,0x80072794:0x34c6e667,
        0x800727a0:0x34076ccc,0x800727ac:0x0c00b750,
        0x800727b4:0x0c018a6b,0x8002b3e8:0x28420088,
        0x8002b424:0x28420041,0x8002b44c:0x28420045,
        0x8002b484:0x2842009d,0x8002b4b0:0x34020507,
        0x80074004:0x34020030}
    for a,w in checks.items():assert word(a)==w,(hex(a),hex(word(a)),hex(w))
    source=(SOURCE/'MKSLAM.C').read_text();moves=(SOURCE/'MOVES.C').read_text()
    assert 'air_slam_init(obj,ANIM_KANO_AIR_SLAM,ANIM_AFB_KANO);' in source
    assert 'flight(obj,SCX(0x60000),SCY(0x30000),SCY(0x8000),4,-1);' in source
    assert 'damage_to_me(0x10,obj);' in source
    assert 'distance_from_ground(obj)<SCY(0xa0)' in moves
    assert 'get_x_dist>SCX(0x50) || get_y_dist>SCY(0x50)' in moves
    return dict(source='MOVES kano_block_close; MKSLAM kano_air_body_slam/air_slam_init/air_slamed_by_kano; MKUTIL flight_call; MKANI double_next_a9/ANI_OFFSET_XY',
        owner_entry='0x80072660',victim_entry='0x80072718',predicate='0x8002b3a0',
        instructions={hex(a):hex(w) for a,w in checks.items()},
        owner_animation=65,victim_animation=53,umk3_victim_animation=61,
        command=dict(button='Block close',minimum_owner_ground_distance=136,
            maximum_x_distance=64,maximum_y_distance=68,minimum_victim_ground_distance_exclusive=156,
            excluded_victim_action=0x0507,transfer='airborn_xfer',legal_button_mask=None),
        first_hold=8,remaining_pair_rate=2,release=12,owner_fall_start=22,
        owner_flight=dict(vx=0,vy=0x14666,gravity=GRAVITY,animation='NEVER_ANI',landing_fields=6),
        victim_flight=dict(vx=0x4cccc,vy=0x28ccc,gravity=GRAVITY,rate=4),
        bounce=dict(vx=0x26666,vy=-0x51999,gravity=GRAVITY,rate=4,retain_cursor=True),damage=16,no_repell=48,
        source_sha256={n:hashlib.sha256((SOURCE/n).read_bytes()).hexdigest() for n in ('MKSLAM.C','MOVES.C','MKANI.C','MKUTIL.C')})


def eligible(own_y,other_y,distance,global_ground=3,boss=False,react_flip_kick=False):
    """Native integer object roots; height is global ground minus object Y."""
    return (not boss and not react_flip_kick and global_ground-own_y>=136 and
        distance<=64 and abs(own_y-other_y)<=68 and global_ground-other_y>156)


def pair(attacker,victim):
    a,_=frames(attacker,65,0);v,_=frames(victim,53,0)
    assert len(a)==len(v)==3 and all(offset is not None for _,_,offset in v)
    out=[]
    for n in range(22):
        k=0 if n<8 else 1 if n<10 else 2
        ap,af,_=a[k];vp,vf,(x,y)=v[k]
        out.append(dict(owner=ap,owner_flip=af,victim=vp,victim_flip=1^vf,
            x=-x,y=y,write=n in (0,8,10),release=n==12))
    return out


def model(attacker,victim,y=-60*65536,face=False,owner_first=True,x=160*65536):
    """Full source wakes, gravity-before-position, including both landings."""
    pair_rows=pair(attacker,victim);air,_=frames(victim,53,1)
    land,_=frames(victim,30,1);getup=script(victim,33,0,4)
    assert all(not dx and not flip for _,_,dx,flip in getup)
    getup_poses=[p for p,t,_,_ in getup for _ in range(t)][:-2]
    tail=[p for p,_,_ in land for _ in range(3)]+[land[-1][0]]*4+getup_poses
    owner_land=attacker.animation(22);oy=y;ox=x;vy=0;vx=x;ty=0;phase=0
    tvy=0;tvx=0;cursor=0;count=0;vp=None;ap=None;first_land=second_land=owner_landing=None
    pending=False;vf=1^face;out=[];owner_end=None;target_end=None;tail_age=0
    direction=-1 if face else 1
    for age in range(256):
        match=False;damage=False;owner_physics=False;target_physics=False
        for actor in ((0,1) if owner_first else (1,0)):
            if actor==0:
                if age<22:
                    r=pair_rows[age];ap=r['owner'];vp=r['victim'] if r['write'] else vp
                    if r['write']:
                        # match_ani_points copies full fractions once; every
                        # OFFSET_XY thereafter overwrites integer halves only.
                        vx=((ox>>16)+direction*r['x'])*65536+(ox&65535)
                        ty=((oy>>16)+victim.ground-attacker.ground+r['y'])*65536+(oy&65535)
                        vf=face^r['victim_flip'];match=True
                    if r['release']:pending=True
                elif owner_landing is None:
                    if age==22:vy=0x14666;oy=min(oy>>16,0)*65536+(oy&65535)
                    elif oy>>16>=0:owner_landing=age;oy&=65535;vy=0;owner_end=age+6
                    if owner_landing is None:owner_physics=True
                if owner_landing is not None and age<owner_end:
                    ap=owner_land[1 if age-owner_landing<3 else 0]
            elif pending or phase:
                fresh=False
                if pending:
                    pending=False;phase=1;fresh=True;tvy=0x28ccc;tvx=direction*0x4cccc;count=1
                    ty=min(ty>>16,0)*65536+(ty&65535)
                if phase in (1,2):
                    if not fresh:
                        count-=1
                        if not count:
                            count=4
                            if cursor<len(air):vp=air[cursor][0];cursor+=1
                        if ty>>16>=0:
                            ty&=65535
                            if phase==1:
                                first_land=age;damage=True;phase=2;tvy=-0x51999;tvx=direction*0x26666;count=1
                            else:
                                second_land=age;phase=3;tvy=tvx=0;tail_age=0;target_end=age+len(tail)
                    if phase in (1,2):target_physics=True
                if phase==3 and tail_age<len(tail):vp=tail[tail_age];tail_age+=1
        pre_oy=oy;pre_ty=ty;pre_vx=vx
        if owner_physics:vy+=GRAVITY;oy+=vy
        if target_physics:tvy+=GRAVITY;ty+=tvy;vx+=tvx
        out.append(dict(age=age,owner_pose=ap,victim_pose=vp,victim_face=vf,owner_y=pre_oy,owner_post_y=oy,
            victim_y=pre_ty,victim_post_y=ty,victim_x=pre_vx,victim_post_x=vx,victim_vx=tvx,
            owner_vy=vy,victim_vy=tvy,match=match,damage=damage,phase=phase,owner_physics=owner_physics,target_physics=target_physics))
        if owner_end is not None and target_end is not None and age>=max(owner_end,target_end):break
    else:raise AssertionError('Air slam did not terminate')
    return dict(fields=out,owner_landing=owner_landing,owner_end=owner_end,first_land=first_land,second_land=second_land,victim_end=target_end,damage=16)


def export(out,sources,maps,allocate):
    import json
    rules=[];flying=[]
    for j,v in enumerate(sources):
        rows=pair(sources[0],v)
        data=b''.join(struct.pack('<HHihHB',maps[0][r['owner']],maps[j][r['victim']]|(r['victim_flip']<<15),
            r['x']*65536,v.ground-sources[0].ground+r['y'],0,24 if r['write'] else 0) for r in rows)
        rules.append((allocate(data),0,255,255,255,255,0,16,12))
        air,_=frames(v,53,1);ids=[maps[j][p]|0x8000 for p,_,_ in air]
        assert 1<=len(ids)<=4
        flying.extend(ids+[ids[-1]]*(4-len(ids)))
    # All owners share the existing paired controller. Unused roster rows
    # alias Kano; Cyrax/Smoke have native common_slam victim continuations.
    from source_robot_air import program as robot_program,owner_program as robot_owner,verify as verify_robot
    from source_robo_pursuit import verify as verify_pursuit
    directories=[list(rules) for _ in sources];robots={}
    for slot,smoke in ((5,False),(7,True)):
        targets=[]
        for j,v in enumerate(sources):
            r=robot_program(sources[slot],v,smoke)
            payload=b''.join(struct.pack('<HHihHB',maps[slot][ap]|af<<15,
                (0x7fff if vp==0x7fff else maps[j][vp])|vf<<15,motion[0],y,motion[1],flags)
                for (ap,af,vp,vf,x,y,flags),motion in zip(r['stream'],r['motion']))
            targets.append((allocate(payload),r['flight'][0],r['owner_end'],r['land'],r['getup'],r['victim_end'],r['owner_flags'],r['damage'],r['release']))
        directories[slot]=targets;robots[slot]=targets
    table=allocate(b''.join(struct.pack('<II7B',*r) for row in directories for r in row))
    owner=[];owner_poses=sources[0].animation(65)
    for age in range(64):
        n=max(0,age-22);y=n*0x14666+GRAVITY*n*(n+1)//2
        post=(n+1)*0x14666+GRAVITY*(n+1)*(n+2)//2 if age>=22 else 0
        picture=maps[0][owner_poses[0 if age<8 else 1 if age<10 else 2]]
        owner.append(struct.pack('<HihHhHH',picture|(0x2000 if age>22 else 0),0,
            y//65536,y&65535,post//65536,post&65535,picture|(0x8000 if age>=22 else 0)))
    owner_rules=[(allocate(b''.join(owner)),64,255,64|2,65)]*len(sources)
    for slot,smoke in ((5,False),(7,True)):
        p=robot_owner(sources[slot],smoke)
        payload=b''.join(struct.pack('<HihHhHH',maps[slot][r['pose']]|(0x2000 if r['floor_test'] else 0),0,
            r['y']//65536,r['y']&65535,r['post_y']//65536,r['post_y']&65535,
            maps[slot][r['pose']]|(0x8000 if r['vertical'] else 0)) for r in p['fields'])
        owner_rules[slot]=(allocate(payload),len(p['fields']),255,64|2,p['animation'])
    owner_rule=allocate(b''.join(struct.pack('<IBBBB',*r) for r in owner_rules))
    flight_rules=[]
    for j,v in enumerate(sources):
        air,_=frames(v,53,1);ids=[maps[j][p] for p,_,_ in air]
        for branch in range(6):
            cursor=branch-1;vy=0x28ccc if not branch else -0x51999;vx=-0x4cccc if not branch else -0x26666;data=[]
            for age in range(64):
                y=age*vy+GRAVITY*age*(age+1)//2
                post=(age+1)*vy+GRAVITY*(age+1)*(age+2)//2
                picture=0xfff if not age else ids[min(max(cursor,0)+(age-1)//4,len(ids)-1)]
                data.append(struct.pack('<HihHhHH',picture|(0x2000 if age else 0),vx,
                    y//65536,y&65535,post//65536,post&65535,picture|0x8000))
            flight_rules.append((allocate(b''.join(data)),64,255,128|64|32,53))
    # Direct wake-indexed aliases avoid runtime divide/clamp arithmetic. The
    # six underlying programs are shared; each fighter directory is512 bytes.
    wake_rules=[]
    for j in range(len(sources)):
        rules_for_fighter=flight_rules[j*6:(j+1)*6]
        wake_rules.append(rules_for_fighter[0])
        wake_rules.extend(rules_for_fighter[1+min(4,(age+3)//4)] for age in range(1,64))
    flight=allocate(b''.join(struct.pack('<IBBBB',*r) for r in wake_rules))
    pursuit,_=frames(sources[5],71,1)
    assert len(pursuit)==3
    grab_frames=[maps[5][p] for p,_,_ in pursuit]+[maps[5][sources[5].animation(24)[0]]]
    grab_address=allocate(struct.pack('<4H',*grab_frames))
    (out/'psx_air_slam_assets.h').write_text('#pragma once\n'+f'#define PSX_AIR_SLAM_RULES {table}UL\n#define PSX_AIR_SLAM_OWNER {owner_rule}UL\n#define PSX_AIR_SLAM_FLIGHT_RULES {flight}UL\n#define PSX_ROBO_GRAB_FRAMES {grab_address}UL\n')
    report=verify(sources[0].executable);report.update(runtime_enabled=True,rules=rules,owner_rule=owner_rule,flight_rules=flight_rules,atlas_ids=[{hex(raw):i for raw,i in m.items() if isinstance(raw,int)} for m in maps],
        robot_air=dict(verify_robot(sources[0].executable),rules=robots,owner_rules=owner_rules,grab_frames=grab_frames,pursuit=verify_pursuit(sources[0].executable),smoke_runtime_enabled=True,cyrax_capture_runtime_enabled=True),
        first_native_ground_y=3,oracle_traces=[dict(victim=j,owner_first=first,trace=model(sources[0],v,owner_first=first)) for j,v in enumerate(sources) for first in (False,True)])
    (out/'air-slam.json').write_text(json.dumps(report,indent=2)+'\n')
