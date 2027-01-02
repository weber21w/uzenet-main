"""MKSLAM robot air slams, sharing body-throw and drop controllers.

Cyrax displays ANIM_ROBO_AIR_SLAM directly. Smoke calls grab_animation,
which resets the owner cursor to ANIM_THROW; his six paired images therefore
come from his body throw, while the victim uses ANIM_AFB_ROBO2.
"""
import hashlib,struct
from source_combat import check_executable,script
from source_throws import frames,common_slam,KEEP,MATCH,WRITE
from source_wasted_audio import RELEASE_FLAG as WASTED_RELEASE
from source_object_flags import function,SOURCE

GRAVITY=0x6ccc
DROP_VY=0x14666
VICTIM_ANIMATION=57
COMMON_VICTIM=1  # Controlled owner releases an independent common_slam victim.
EXPLICIT_COMBO=2  # air_slamed_by_robo2 adds p_hit and raw p_damage itself.


def verify(exe):
    base=check_executable(exe)
    def word(a):return struct.unpack_from('<I',exe,a-base+2048)[0]
    checks={0x80097848:0x80072b4c,0x80097860:0x800727d8,
        0x80072b58:0x34050006,0x80072b68:0x34060039,
        0x80072b80:0x34040006,0x80072b88:0x34040003,
        0x800727e4:0x34050006,0x800727f8:0x34060039,
        # robo2_block_close: scom_robo_air_grab; descending-floor guard.
        0x8002c734:0x24c6c1d8,0x8002c7c4:0x28420028,
        # robo2_lp_close: PC_ROBO_AIR=3, |dy|<=40 and |dx|<=64.
        0x8002c644:0x34020003,0x8002c688:0x28420029,
        0x8002c6b0:0x28420041}
    for a,w in checks.items():assert word(a)==w,(hex(a),hex(word(a)),hex(w))
    cyrax=function('MKSLAM.C','robo2_air_slam')
    smoke=function('MKSLAM.C','smoke_air_slam')
    assert 'match_him_with_me_f();' in cyrax and 'double_next_a9();' in cyrax
    assert 'process_sleep(6);' in cyrax and 'double_mframew(3);' in cyrax
    assert 'grab_animation(4);' in smoke and 'process_sleep(3);' in smoke
    assert 'double_mframew(3);' in smoke
    assert 'get_char_ani(ANIM_TABLE1,ANIM_THROW);' in function('MKSLAM.C','grab_animation')
    assert 'common_slam(0x19);' in function('MKSLAM.C','air_slamed_by_robo2')
    assert 'current_proc->pdata.p_damage+=0x19;' in function('MKSLAM.C','air_slamed_by_robo2')
    header=(SOURCE/'MKSLAM.H').read_text()
    assert '#define thrown_by_smoke thrown_by_tusk' in header
    assert '#define thrown_by_tusk thrown_by_lia' in header
    assert 'common_slam(32);' in function('MKSLAM.C','thrown_by_lia')
    for name in ('drop_down_land','drop_down_land_jump'):
        assert 'flight(current_proc->pa8,SCX(0),SCY(0x18000),SCY(0x8000),NEVER_ANI,-1);' in function('MKSLAM.C',name)
    return dict(source=['MKSLAM robo2_air_slam/smoke_air_slam/air_slamed_by_robo2/common_slam',
        'MKSLAM grab_animation/drop_down_land/drop_down_land_jump',
        'MKANI double_next_a9/ANI_OFFSET_XY; MKUTIL flight_call'],
        instructions={hex(a):hex(w) for a,w in checks.items()},
        owner_animation=dict(Cyrax=71,Smoke=35),victim_animation=57,
        umk3_victim_animation=65,damage=dict(Cyrax=25,Smoke=32),
        initial_full_root_match=dict(Cyrax=True,Smoke=False),
        cyrax_command=dict(address='0x8009c1d8',directions=['Down','Forward'],button='Block',window_ticks=24,
            maximum_capture_dx=64,maximum_capture_dy=40,descending_minimum_ground_distance=40,process_sleep_flag=3),
        drop=dict(vy=DROP_VY,gravity=GRAVITY,animation='NEVER_ANI',landing_fields=6),
        source_sha256={n:hashlib.sha256((SOURCE/n).read_bytes()).hexdigest() for n in ('MKSLAM.C','MKSLAM.H','MKANI.C','MKUTIL.C')})


def pair(attacker,victim,smoke=False):
    """Owner wake rows before xfer_to_thrown; offsets remain root-relative."""
    held,_=frames(victim,VICTIM_ANIMATION,0)
    assert len(held)==6 and all(off is not None and not flip for _,flip,off in held)
    if smoke:
        grab,_=frames(attacker,35,0);own,_=frames(attacker,35,1)
        assert len(own)==len(held)
        rows=[dict(owner=p,owner_flip=f,victim=KEEP,victim_flip=1,x=0,y=0,flags=0)
              for p,f,_ in grab for _ in range(4)]
        rows.extend(dict(rows[-1]) for _ in range(3))
    else:
        own,_=frames(attacker,71,0);assert len(own)==len(held);rows=[]
    for k,((ap,af,_),(vp,vf,(x,y))) in enumerate(zip(own,held)):
        row=dict(owner=ap,owner_flip=af,victim=vp,victim_flip=1^vf,
            x=-x if not vf else x,y=victim.ground-attacker.ground+y,flags=MATCH|WRITE)
        rows.append(row)
        for _ in range((6 if not smoke and not k else 3)-1):
            rows.append(dict(row,flags=0))
    assert len(rows)==(29 if smoke else 21)
    return rows


def program(attacker,victim,smoke=False):
    """Shared 13-byte paired rows, including independent common_slam flight."""
    rows=pair(attacker,victim,smoke);release=len(rows);x=rows[-1]['x']*8
    flight,motion,land,getup,parameters=common_slam(victim,release,x,1)
    owner=rows[-1]['owner'];flip=rows[-1]['owner_flip']
    stream=[(r['owner'],r['owner_flip'],r['victim'],r['victim_flip'],r['x']*8,r['y'],r['flags']) for r in rows]
    stream.extend((owner,flip,*r) for r in flight)
    # The controlled owner has an independently detected floor and landing.
    return dict(animation=57,release=release,owner_end=255,owner_flags=COMMON_VICTIM|WASTED_RELEASE|(0 if smoke else EXPLICIT_COMBO),fall_start=release+10,
        land=land,getup=getup,victim_end=release+len(flight),length=len(stream),
        damage=32 if smoke else 25,stream=stream,
        motion=[(r['x']*65536,0) for r in rows]+motion+[(x*8192,0)]*(len(flight)-len(motion)),
        flight=parameters,no_repell=48)


def owner_program(attacker,smoke=False,count=128):
    """Static pair/release holds followed by the shared gravity-first drop."""
    rows=pair(attacker,attacker,smoke);fall_start=len(rows)+10
    poses=[r['owner'] for r in rows];last=poses[-1];result=[]
    for age in range(count):
        n=max(0,age-fall_start)
        y=n*DROP_VY+GRAVITY*n*(n+1)//2
        post=(n+1)*DROP_VY+GRAVITY*(n+1)*(n+2)//2 if age>=fall_start else 0
        result.append(dict(pose=poses[age] if age<len(poses) else last,
            y=y,post_y=post,floor_test=age>fall_start,vertical=age>=fall_start))
    return dict(animation=35 if smoke else 71,fall_start=fall_start,fields=result)


def model(attacker,victim,smoke=False,owner_first=True,mirror=False,
          owner_x=160*65536+12345,victim_x=200*65536+54321,
          owner_y=-60*65536+12345,victim_y=-50*65536+54321):
    """Independent process visits and global physics through both recoveries.

    Use integer-half ANI stores while preserving the object's own fractions.
    common_slam grounds before its first flight sleep; the interrupted owner
    controller is not used to reconstruct the victim's trajectory.
    """
    pairs=pair(attacker,victim,smoke);release=len(pairs);drop=release+10
    ox,tx,oy,ty=owner_x,victim_x,owner_y,victim_y
    owner_pose=None;victim_pose=None;owner_land=owner_end=target_end=None
    ovy=tvy=tvx=0;pending=False;phase=0;cursor=1;count=1;tail_age=0
    floor=[p for p,_,_,_ in script(victim,30,1,1)]
    getup=[p for p,t,_,_ in script(victim,33,0,4) for _ in range(t)][:-2]
    tail=[p for p in floor for _ in range(3)]+[floor[-1]]*4+getup
    jump=attacker.animation(22);out=[];land=None
    for age in range(256):
        owner_physics=target_physics=False;damage=False;write=False
        for who in ((0,1) if owner_first else (1,0)):
            if who==0:
                if age<len(pairs):
                    r=pairs[age];owner_pose=r['owner']
                    if not age and not smoke:
                        tx=ox;ty=((oy>>16)+victim.ground-attacker.ground)*65536+(oy&65535)
                    if r['flags']&WRITE:victim_pose=r['victim'];write=True
                    if r['flags']&MATCH:
                        dx=-r['x'] if mirror else r['x']
                        tx=((ox>>16)+dx)*65536+(tx&65535)
                        ty=((oy>>16)+r['y'])*65536+(ty&65535)
                elif age==release:pending=True
                if age>=drop and owner_land is None:
                    if age==drop:ovy=DROP_VY;oy=min(oy>>16,0)*65536+(oy&65535)
                    elif oy>>16>=0:owner_land=age;oy&=65535;owner_end=age+6;ovy=0
                    if owner_land is None:owner_physics=True
                if owner_land is not None and age<owner_end:owner_pose=jump[1 if age-owner_land<3 else 0]
            elif pending or phase:
                fresh=False
                if pending:
                    pending=False;phase=1;fresh=True;ty&=65535
                    tvy=-0x51999;tvx=-0x26666 if ox>tx else 0x26666
                    victim_pose=floor[0];damage=True
                if phase==1:
                    if not fresh:
                        count-=1
                        if not count:
                            count=4
                            if cursor<len(floor):victim_pose=floor[cursor];cursor+=1
                        if ty>>16>=0:
                            land=age;ty&=65535;tvy=tvx=0;phase=2;tail_age=0;target_end=age+len(tail)
                    if phase==1:target_physics=True
                if phase==2 and tail_age<len(tail):victim_pose=tail[tail_age];tail_age+=1
        pre_y=ty
        if owner_physics:ovy+=GRAVITY;oy+=ovy
        if target_physics:tvy+=GRAVITY;ty+=tvy;tx+=tvx
        out.append(dict(age=age,owner_x=ox,victim_x=tx,owner_y=oy,victim_y=ty,
            victim_pre_y=pre_y,owner_pose=owner_pose,victim_pose=victim_pose,
            damage=damage,write=write,phase=phase,owner_end=owner_end,victim_end=target_end))
        if owner_end is not None and target_end is not None and age>=max(owner_end,target_end):break
    else:raise AssertionError('Robot air slam did not recover')
    return dict(fields=out,release=release,first_victim_wake=release+int(not owner_first),
        owner_land=owner_land,owner_end=owner_end,victim_land=land,victim_end=target_end,
        damage=32 if smoke else 25)
