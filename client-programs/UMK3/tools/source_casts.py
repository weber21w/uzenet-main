"""MKZAP casting poses/sleeps from UMK3 source and verified MK3 call sites.

The common programs retain the far/miss path. A successful growing-projectile
check jumps to that program's post-release sleep, skipping the unused windup.
"""
import struct
from source_combat import check_executable,part_start,CHARACTERS


def prechecks():
    """MKZAP osz_forward_entry/lk_zap_entry; strike_check_box takes SCX/SCY.

    Scale offset and size separately: this call bypasses STRKTBL geometry.
    Both use the caster's matched multipart root and the projectile's flags.
    """
    boxes=[(0x60,0x2d,0x28,0x10),(0x60,0x2d,0x28,0x10),
           (0x88,0x2d,0x50,0x10),(0xa4,0x2d,0x6c,0x10),
           (0xb5,0x2d,0x66,0x10),
           (0x39,9,0x29,0x20),(0x80,0xe,0x71,0x13),
           (0xa4,0x10,0x5f,0x13),(0xd0,0x10,0x71,0x13)]
    return [dict(fighter=2 if i<5 else 5,
        field=9+i*3 if i<5 else 16+(i-5)*4,raw_box=list(b),
        box=[b[0]*80//100,b[1]*85//100,b[2]*80//100,b[3]*85//100])
        for i,b in enumerate(boxes)]


def actor_events(fighter,part,rate,animation=36):
    """Only the actor channel sleeps; SLADD/SLANI never become body images."""
    pos=part_start(fighter,animation,part);events=[];actor=None;seen=set()
    if part:actor=fighter.animation(animation,part-1)[-1]
    for _ in range(256):
        assert pos not in seen,'Cast script loop';seen.add(pos)
        code=fighter.u32(pos);pos+=4
        if not code:return events
        if code==1:pos=fighter.u32(pos)
        elif code==5:
            actor=fighter.u32(pos);pos+=4;events.append((actor,0))
        elif code==6:
            callback=fighter.u32(pos);pos+=4
            assert callback in (5,7,9,10),('Unsupported caster callback',callback)
        elif code==11:
            slave=fighter.u32(pos);pos+=4;assert slave>15
        elif code in (12,14):
            slave=fighter.u32(pos);pos+=4;assert slave>15
            if code==14:
                assert actor is not None;events.append((actor,rate))
        elif code>15:
            actor=code;events.append((actor,rate))
        else:raise ValueError(('Unsupported casting command',code))
    raise ValueError('Unterminated casting script')


def recover(exe,fighters):
    base=check_executable(exe)
    def word(a):return struct.unpack_from('<I',exe,a-base+2048)[0]
    routines=[word(0x80096ee4+i*4) for i in (0,12,1,22)]
    assert routines==[0x8006c800,0x80069c54,0x8006ced4,0x8006bab0]
    checks={0x8006c844:0x34040003,0x8006c854:0x34040003,
        0x8006c86c:0x34040004,0x8006c874:0x34040018,
        0x80069c80:0x34040003,0x80069d3c:0x34040010,
        0x80069d50:0x34040004,0x80069d58:0x34040004,
        0x8006cf18:0x34040003,0x8006cf30:0x34040023,
        0x8006bb04:0x34040004,0x8006bc70:0x34040010,
        0x8006bc88:0x34040003,0x8006bc90:0x34040004,
        0x8006ba88:0x34040004,0x8006ba90:0x00002821}
    assert word(0x80096ee4+23*4)==0x8006ba34
    for a,v in checks.items():assert word(a)==v,(hex(a),hex(word(a)))
    def expand(events):return [p for p,ticks in events for _ in range(ticks)]
    # robo_open_chest_fast, do_proj_sitting_duck and robo_close_chest.
    for a,v in {0x8006aba8:0x34050005,0x8006abb8:0x34060026,0x8006abd0:0x34040020}.items():assert word(a)==v,hex(a)
    # do_proj_robo_net: robo_open_chest, net offset -19/40, sleep 27, backwards_ani(4).
    assert word(0x80096ee4+11*4)==0x8006b6bc
    for a,v in {0x8006b6f0:0x0c01ae46,0x8006b760:0x2405ffed,0x8006b76c:0x34060028,0x8006b79c:0x3404001b,0x8006b7ac:0x34040004,0x8006b934:0x0c014618,0x8006b938:0x34040004}.items():assert word(a)==v,hex(a)
    records=[]
    for slot,(character,f) in enumerate(zip(CHARACTERS,fighters)):
        if slot==4:
            chest=f.animation(65);assert len(chest)==2
            poses=[p for p in chest for _ in range(4)];release=len(poses)
            poses+=[poses[-1]]*32+[p for p in reversed(chest) for _ in range(4)]
            records.append(dict(character=character,routine='0x8006ab68',startup_events=[(p,4) for p in chest],
                release=release,length=len(poses),poses=poses,sound_field=0,slave_offset=[5,38],
                branch='opponent not reacting; both rockets'))
            continue
        if slot==7:
            # MK3 Smoke spear (zap 0x1e, 0x80068d44): his chest opens
            # (special 0, mframew 3), the spear forms at (-230,34) and flies
            # at 8 px a field; he waits 24+24 fields, then the chest closes.
            for a,v in {0x80068d70:0x0c01c85e,0x80068d88:0x34040003,0x80068db0:0x2405ff1a,
                    0x80068dbc:0x34060022,0x80068e04:0x34040018,0x80068e18:0x34040018,0x80068e70:0x3c050008}.items():
                assert word(a)==v,hex(a)
            chest=f.animation(65);assert len(chest)==2
            poses=[p for p in chest for _ in range(3)];release=len(poses)
            poses+=[poses[-1]]*48+[p for p in reversed(chest) for _ in range(3)]
            records.append(dict(character=character,routine='0x80068d44',startup_events=[(p,3) for p in chest],
                release=release,length=len(poses),poses=poses,sound_field=0,slave_offset=[-230,34],
                branch='spear'))
            continue
        if slot==5:
            # do_proj_robo_net: robo_open_chest (mframew 4), net at (-19,40),
            # sitting duck for 27 fields, then the chest closes backwards at 4.
            chest=f.animation(65);assert len(chest)==2
            poses=[p for p in chest for _ in range(4)];release=len(poses)
            poses+=[poses[-1]]*27+[p for p in reversed(chest) for _ in range(4)]
            records.append(dict(character=character,routine='0x8006b6bc',startup_events=[(p,4) for p in chest],
                release=release,length=len(poses),poses=poses,sound_field=0,slave_offset=[-19,40],
                branch='net'))
            continue
        if slot==6:
            # bomb33: animate_a0_frames(3,3), the grenade at (25,27), then
            # mframew(4) over the rest, sleep 0x10, backwards_ani2(3).
            for a,v in {0x8006a228:0x0c014ef3,0x8006a230:0x34040003,0x8006a238:0x34050003,
                    0x8006a274:0x34050019,0x8006a27c:0x3406001b,0x8006a2b4:0x34040004,
                    0x8006a2bc:0x34040010,0x8006a2c0:0x34040003}.items():assert word(a)==v,hex(a)
            body=f.animation(65);assert len(body)==6
            startup=[(p,3) for p in body[:3]]
            poses=expand(startup);release=len(poses)
            poses+=[p for p in body[3:] for _ in range(4)]+[body[-1]]*16
            poses+=[p for p in reversed(body) for _ in range(3)]
            records.append(dict(character=character,routine='0x8006a204',startup_events=startup,
                release=release,length=len(poses),poses=poses,sound_field=0,slave_offset=[25,27],
                branch='grenade'))
            continue
        startup=actor_events(f,0,4 if slot==3 else 3)
        poses=expand(startup);assert poses
        release=len(poses)
        if slot==0:
            # pose_a9(0), sleep(3), then double_mframew(3). The slave END
            # controls that loop; its six pictures consume six actor frames.
            assert len(f.animation(55))==len(startup)-1==6
            poses+=expand(actor_events(f,1,4));poses += [poses[-1]]*24
        elif slot==1:
            # Five three-field growing-ice checks precede free flight.
            poses += [poses[-1]]*15;release=len(poses)
            poses += [poses[-1]]*16;poses += expand(actor_events(f,3,4))
        elif slot==2:poses += [poses[-1]]*35
        else:
            # Three SLANI_SLEEP prechecks hold the last actor image.
            poses += expand(actor_events(f,1,4));release=len(poses)
            poses += [poses[-1]]*16;poses += expand(actor_events(f,2,4))
        records.append(dict(character=character,routine=hex(routines[slot]),
            startup_events=startup,release=release,length=len(poses),poses=poses,
            sound_field=0,branch='far/miss; no pre-projectile contact'))
        if slot==0:records[-1]['umk3_zap_timestamp_field']=release+sum(t for p,t in actor_events(f,1,4))
    low_start=actor_events(fighters[3],0,4,65)
    low_poses=expand(low_start)+expand(actor_events(fighters[3],1,4,65))
    low_release=len(low_poses)
    low_poses+=[low_poses[-1]]*24;low_poses+=expand(actor_events(fighters[3],2,4,65))
    low=dict(character=13,variant='low-fireball',animation=65,routine='0x8006ba34',startup_events=low_start,
        release=low_release,length=len(low_poses),poses=low_poses,sound_field=0,
        slave_offset=[23,40],precheck_fields=[12,16,20,24],
        source='MKZAP do_proj_lk_zap_lo/lk_zap_entry; MKUTIL lower_dragon (CALLA10); supplied MK3 raw animation65')
    return dict(authority='UMK3 MKZAP/MKANI with verified shared MK3 instructions and fighter scripts',
        source=['MKZAP.C:do_proj_kano_zap/setup_proj_obj/do_proj_sitting_duck',
                'MKZAP.C:do_proj_sz_zap/osz_forward_entry/sz_post_zap',
                'MKZAP.C:do_proj_sonya_zap/do_proj_lk_zap_hi/lk_zap_entry/lk_prezap',
                'MKANI.C:double_next_a9/mframew/do_next_a9_frame'],
        instructions={hex(a):hex(v) for a,v in checks.items()},fighters=records,liu_low=low,
        prechecks=prechecks(),precheck_contact='Jump to release age and its post-release recovery; do not spawn a free projectile.',
        limitations='Growing/slave artwork and impact processes remain unfinished. Native projectile roots, flight physics, animation and initial contact boxes use specials.json; stance timing and retained entry pictures use ground.json.')
