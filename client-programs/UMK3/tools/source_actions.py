"""MKPROP process paths and MKSTAT air_strike, checked against SCUS_94201.

Sixteen-byte field records reuse the port's SPI pose/movement/contact machinery.
Y retains the native PS1 integer and fractional displacement.
"""
import struct
from source_combat import check_executable,script

KEEP=0xfff
ACTIVE,FALL,WAIT,END=1,2,4,8
RELATIVE=1
LAND_UP,LAND_ANGLE=2,4


def verify(exe):
    base=check_executable(exe)
    def word(a):return struct.unpack_from('<I',exe,a-base+2048)[0]
    assert tuple(word(0x80096e4c+i*4) for i in (0,16,12,14))==(
        0x80065ec4,0x80067a80,0x800678b4,0x80068394)
    assert word(0x80096e4c+8*4)==0x80065c3c # prop_do_robo_tele
    checks={0x80065ed4:0x3411001a,0x80065f38:0x3406000d,
        0x80065f70:0x2a220015,0x8006607c:0x34c63334,
        0x80066080:0x34075199,0x80067af0:0x3402001c,
        0x80067b1c:0x2c420015,0x80067b90:0x34040003,
        0x80067bd4:0x34040016,0x8006790c:0x3442cccd,
        0x80067934:0x28420051,0x8006797c:0x3410001a,
        0x800679e4:0x3404000a,0x80067a38:0x34076ccc,
        0x80068414:0x2443fff8,0x80068434:0x00021cc3,
        0x80068444:0x34423333,0x8006848c:0x34c66666,
        0x80076178:0x0c00ba7e, # do_knee calls init_special
        0x80076280:0x0c00ba7e, # do_elbow calls init_special
        0x8002ea18:0x94420478, # read own p_ganiy
        0x8002ea24:0xa602001a, # overwrite integer Y only; retain low fraction
        0x80065c88:0x3c020005,0x80065c8c:0x34428666,0x80065c94:0x34028800, # teleport fall
        0x80065ccc:0x2405ffcd,0x80065cdc:0x3442599a,0x80065cf4:0x2402ae67, # 51 behind, then rise
        0x80065d08:0x34040005,0x80065d48:0x28630029,0x80065d88:0x3402b000,0x80065d8c:0x3402f000,
        0x800684bc:0x34020008,0x8006863c:0x34040014,
        0x80068654:0x34078800,0x8002d8bc:0x3405000f,
        0x8002d908:0x34050010,0x8002da04:0x3405000f,
        0x8002dadc:0x34050010,0x8002dbd4:0x34040001}
    for a,w in checks.items():assert word(a)==w,(hex(a),hex(word(a)),hex(w))
    # Calls in the supplied executable independently establish sleep/scan/
    # animation order, including the pictures retained on a successful hit.
    calls={0x80065f24:0x8002df90,0x80065f68:0x80027200,
        0x80065f98:0x8004fb24,0x80065fb4:0x80051de8,
        0x80067ac4:0x8002df90,0x80067af8:0x80027200,
        0x80067b00:0x80051de8,0x80067b44:0x8004fb24,
        0x80067978:0x8002df90,0x80067988:0x80027200,
        0x80067990:0x80051de8,0x800679b4:0x8004fb24,
        0x800683dc:0x8002df90,0x800684c4:0x80027200,
        0x80068510:0x8004fb24,0x80068594:0x80051de8}
    for a,target in calls.items():assert word(a)==0x0c000000|((target>>2)&0x3ffffff),(hex(a),hex(word(a)))
    # prop_do_stick_sweep (table entry 0x12): towards 0x4cccc, ANIM_SWAT_STICK
    # (table 2, 2), mframew(4), stop_me, strike check 0x17; a clean hit
    # sleeps 6, shows one frame for 4; otherwise one frame for 0x20 fields,
    # then mframew(4) back to stance.
    assert word(0x80096e4c+0x12*4)==0x80064bb0
    sweep={0x80064be4:0x3c060004,0x80064bf4:0x34c6cccc,0x80064bf8:0x34040001,0x80064c00:0x34050002,
        0x80064c08:0x34040004,0x80064c34:0x8c44005c,0x80064c68:0x34040006,0x80064c78:0x34040004,
        0x80064ca0:0x34040020,0x80064ca8:0x34040004}
    for a,w in sweep.items():assert word(a)==w,(hex(a),hex(word(a)),hex(w))
    sweep_calls={0x80064bf0:0x8002df90,0x80064c04:0x80051860,0x80064c0c:0x8004efd8,0x80064c38:0x8004fb24,
        0x80064c64:0x80027200,0x80064c6c:0x800510f0,0x80064c74:0x80027200,0x80064c94:0x800510f0,
        0x80064c9c:0x80027200,0x80064ca4:0x80051860}
    for a,target in sweep_calls.items():assert word(a)==0x0c000000|((target>>2)&0x3ffffff),hex(a)
    checks.update(sweep);calls.update(sweep_calls)
    return dict(prop_table='0x80096e4c',instructions={hex(a):hex(w) for a,w in checks.items()},
                phase_calls={hex(a):hex(v) for a,v in calls.items()},
                phase_authority='MKINIT process_dispatch then MKOBJ gravity_n_bounds/display_object_lists; MKPROP assigns velocity before first sleep and stops/recoils on contact before physics',
                air_checks=[15,16,16,15],air_rate=3,air_contact_pause=8,
                landing_authority='UMK3 MKSTAT.C jump_up_land_jsrp/angle_jump_land_jsrp/allow_moves; MKUTIL.C back_to_normal; MKJOY.C bt_stance',
                landing_fields=dict(up=6,angle=3),
                landing_control='Fresh face-button/Block closes interrupt; direction and Run wait. Human allow_moves clears ACT_LAND.',
                air_combo=dict(authority='UMK3 MKSTAT.C combo_air_pause/cap_elbow/cap_knee/air_combo_setup; MKANI.C match_ani_points/multi_adjust_xy; MKREACT.C reaction_start_chores',
                    eligible=['upright punch','upright kick','directional punch'],pause=8,ground_check=4,human_scans=[5,6,7,8],cpu_elbow=4,
                    selectors=['HP','HK'],priority='HP',native_x_offset=51,
                    placement='Copy victim full root and facing, flip, then signed -SCX(0x40); close attack init_special re-grounds integer Y to own floor while retaining matched X and Y fractions.',
                    grounding_calls={'knee':'0x80076178','elbow':'0x80076280','own_floor_load':'0x8002ea18','integer_y_store':'0x8002ea24'},
                    eligibility='is_he_airborn: integer Y differs from floor OR nonzero vertical velocity, including controlled flight and reaction touchdown wakes.',
                    no_block='Unblocked original air hit sets M_NOBLOCK; unblocked elbow/knee reaction sets it again. Block reactions and back_to_normal clear it.',
                    provenance='UMK3 source behavior; supplied MK3 executable supplies shared art and ground combo graphs, not this UMK3 followup branch.'))


def recipes(fighter,slot):
    def poses(a,part=0):return [p for p,_,dx,flip in script(fighter,a,part,1) if not dx and not flip]
    jump=poses(22);land=[(jump[1],0,0,0)]*3+[(jump[0],0,0,0)]*3
    programs=[]
    def field(pose,velocity=0,y=0,flags=0,post=None,collision=None,vertical=False):
        return (pose,0,y//65536,flags,y&65535,velocity,
                y if post is None else post,pose if collision is None else collision,vertical)
    def add(name,stream,landing=0,relative=False,animation=38,terminal=True,landing_control=0,phase_ring=None):
        # reaction_exit retains the last object picture until stance wakes.
        if terminal:stream=stream+[(stream[-1][0],0,0,END)]
        assert len(stream)<256 and all(-32768<=r[2]<=32767 for r in stream)
        fractions=[r[4] if len(r)>=5 else 0 for r in stream]
        velocities=[r[5] if len(r)>=6 else r[1]*8192 for r in stream]
        post=[r[6] if len(r)>=7 else r[2]*65536+f for r,f in zip(stream,fractions)]
        collision=[r[7] if len(r)>=8 else r[0] for r in stream]
        vertical=[bool(r[8]) if len(r)>=9 else False for r in stream]
        x=last=0;rows=[]
        for r,v in zip(stream,velocities):
            x+=v;q=x//8192;rows.append((r[0],q-last,r[2],r[3]));last=q
        assert all(-128<=r[1]<=127 for r in rows)
        programs.append(dict(name=name,stream=rows,fractions=fractions,velocities=velocities,
            post_y=post,collision_poses=collision,vertical_velocity=vertical,length=len(stream),landing=landing,
            flags=(RELATIVE if relative else 0)|landing_control,animation=animation,
            landing_control='angle' if landing_control==LAND_ANGLE else 'up' if landing_control==LAND_UP else None))
        if phase_ring is not None:
            programs[-1]['phase_ring']=phase_ring
            programs[-1]['phase_indices']=[((n-1)//2)%len(phase_ring) if 0<n<landing else None for n in range(len(stream))]
        return len(programs)-1
    def flight(stream,vx,vy,g,frames,rate,loop=False):
        y=0
        for n in range(64):
            # flight_call assigns velocities before sleeping. MKINIT applies
            # gravity and MKOBJ integrates on that same field, after contacts.
            index=max(0,n-1)//rate
            pose=frames[index%len(frames) if loop else min(index,len(frames)-1)] if n else KEEP
            flags=FALL if n and vy>=0 else 0
            moving=bool(vy);vy+=g;post=y+vy
            stream.append(field(pose,vx,y,flags,post,vertical=moving));y=post
        return len(stream)
    if slot==1:
        roll=fighter.animation(26)[1:];miss=[];previous=KEEP
        for n in range(27):
            picture=roll[((n-1)//3)%len(roll)] if n else KEEP
            flags=(ACTIVE if n>=7 else 0)|(END if n==26 else 0)
            miss.append(field(picture,0x80000 if n<26 else 0,13<<16,flags,
                              0 if n==26 else 13<<16,previous))
            previous=picture
        miss_id=add('ball-miss',miss,terminal=False)
        hit=[]
        for blocked in (False,True):
            stream=[];landing=flight(stream,-0xcccc if blocked else -0x40000,-0x6cccc,0x5199,roll,2,True)
            stream+=land
            hit.append(add('ball-block' if blocked else 'ball-hit',stream,landing,True,landing_control=LAND_UP,phase_ring=roll))
    elif slot==2:
        slide=poses(67);miss=[]
        for n in range(29):
            pose=slide[min((n-1)//4,len(slide)-1)] if n else KEEP
            miss.append(field(pose,0x66666 if n<28 else 0,flags=ACTIVE if n>=9 else 0))
        recovery=[(slide[1],0,0,0)]*4+[(slide[0],0,0,0)]*4
        miss_id=add('slide-miss',miss+[(slide[-1],0,0,0)]*21+recovery)
        stream=[field(slide[2],0x33333) for _ in range(3)]
        # stop_me then wait_for_landing always sleeps at least one field.
        stream+=[field(slide[2],flags=WAIT)]
        hit=[add('slide-hit',stream+recovery),add('slide-block',[(KEEP,0,0,0)]*22+recovery)]
    elif slot==3:
        square=poses(68);miss=[];y=0
        while -y//65536<81:
            post=y-0xa3333;miss.append(field(jump[-1],y=y,post=post,vertical=True));y=post
        miss.append(field(jump[-1],0x80000,y)) # horizontal process starts before its first sleep
        vy=0x1b333
        for n in range(1,27):
            pose=square[min((n-1)//3,len(square)-1)]
            if n<26:miss.append(field(pose,0x80000,y,ACTIVE))
            else:
                vy+=0x6ccc;post=y+vy
                # The last miss scan precedes pose_a9(JUMPUP,1)/flight_call.
                miss.append(field(jump[1],0,y,ACTIVE,post,pose,vertical=True));y=post
        while y//65536<0:
            pre=y;vy+=0x6ccc;y+=vy;miss.append(field(jump[1],y=pre,flags=FALL,post=y,vertical=True))
        landing=len(miss)
        miss_id=add('square-miss',miss+land,landing,landing_control=LAND_UP)
        stream=[(poses(24)[2],0,0,0)]*10
        landing=flight(stream,0,0x1b333,0x6ccc,[jump[1]],1)
        branch=add('square-contact',stream+land,landing,True,landing_control=LAND_UP)
        hit=[branch,branch]
    elif slot==4:
        # prop_do_tele_explode without the limb objects: animate2_a9(3) of
        # part 0, one sleep, then hidden through teleport_next_to, the
        # 0x0a sleep and the 0x10 limb return, and backwards_ani2(3).
        explode=[p for p,_,_,_ in script(fighter,72,0,3)];assert len(explode)==2
        # A whole body below the floor hides him, as for Sektor's fall; the
        # renderer's span shift only reaches 124 rows (186 native pixels).
        depth=fighter.ground*65536;assert fighter.ground*2//3<=124
        stream=[field(p) for p in explode for _ in range(3)]
        stream+=[field(explode[-1],y=depth,post=depth)]*(1+10+16)
        stream+=[field(p) for p in reversed(explode) for _ in range(3)]
        miss_id=add('teleport-explode',stream);hit=[miss_id,miss_id]
    elif slot in (6,8):
        # Sektor and Smoke share the robot sheets and MK3's body propel 8.
        # prop_do_robo_tele: fall through the floor, appear 51 pixels behind
        # the opponent and punch upward. The runtime leaves the fall when the
        # root is a whole body below the floor, wherever it started.
        fall=[];y=0;vy=0x58666;sink=script(fighter,13,0,1)[-1][0]
        for n in range(48):
            vy+=0x8800;post=y+vy
            fall.append(field(sink,y=y,post=post,vertical=True));y=post
        assert y>>16>=fighter.ground*2
        miss_id=add('teleport-fall',fall,terminal=False)
        punch=poses(68);assert len(punch)==5;hit=[]
        for blocked in (False,True):
            y=fighter.ground*65536;vy=-0x7a666;g=-0x5199;stream=[];previous=sink
            count=1;cursor=0;above=None
            for n in range(120):
                # next_anirate precedes the scan; the flight_call after the
                # floor line restarts its sleep count, not its cursor.
                picture=previous
                if n:
                    count-=1
                    if not count:picture=punch[min(cursor,4)];cursor+=1;count=5
                if above is not None and y>>16>=0:break
                scan=n and (y>>16<=40 if above is None else vy<0)
                if n and above is None and y>>16<=0:above=n;g=0xb000 if blocked else 0xf000;count=1
                pre=y;vy+=g;y+=vy
                stream.append(field(picture,y=pre,flags=(ACTIVE if scan else 0)|(FALL if above is not None and vy-g>=0 else 0),post=y,collision=picture,vertical=True))
                previous=picture
            landing=len(stream)
            hit.append(add('teleport-blocked' if blocked else 'teleport-punch',stream+land,landing,landing_control=LAND_UP,animation=68))
            programs[-1]['above']=above
        assert programs[hit[0]]['above']==programs[hit[1]]['above']
    elif slot==7:
        # Stryker's baton trip, prop_do_stick_sweep. Pictures follow the
        # slide's one-field lag behind the process wake.
        swing=poses(67);back=poses(67,1);assert len(swing)==4 and len(back)==5
        def picture(n):
            if not n:return KEEP
            if n<=16:return swing[(n-1)//4]
            if n<=48:return back[0]
            return back[1+(n-49)//4]
        miss=[field(picture(n),0x4cccc if n<16 else 0,flags=ACTIVE if n==16 else 0) for n in range(64)]
        miss_id=add('stick-miss',miss)
        hit=[add('stick-hit',[field(swing[-1])]*7+[field(back[0])]*3),
             add('stick-block',[field(swing[-1])]+miss[17:])]
    else:
        fly=poses(68);recover=[(p,0,0,0) for p in poses(68,1) for _ in range(3)]
        miss_id=0
        # MKREPELL limits pre-physics spacing to243, but two8-pixel steps
        # can leave259 at the next command dispatch: (259-8)//8=31.
        for trip in range(1,32):
            vy=-min(0x36666,0x1b3333//trip);y=0;previous=KEEP
            stream=[field(KEEP,0x80000,y,post=vy,vertical=True)];y=vy
            for n in range(1,trip+1):
                pose=fly[min(n-1,len(fly)-1)]
                if n==trip:vy+=0x8800
                post=y+vy
                stream.append(field(pose,0x80000,y,ACTIVE if n>=8 else 0,post,previous,vertical=True))
                previous=pose;y=post
            while y//65536<0:
                pre=y;vy+=0x8800;y+=vy
                stream.append(field(previous,0x80000,pre,FALL if vy-0x8800>=0 else 0,y,vertical=True))
            landing=len(stream)
            add('flying-miss-%d'%trip,stream+recover,landing)
        hit=[]
        for blocked in (False,True):
            stream=[(KEEP,0,0,0)]*20
            landing=flight(stream,0,0,0x8800,[KEEP],1)
            stream+=recover
            if blocked:stream+=[(fighter.animation(0)[0],0,0,0)]*10
            hit.append(add('flying-block' if blocked else 'flying-hit',stream,landing,True))
    airs=[];air_data=[]
    for kind,(ani,checks) in enumerate(zip((24,23,24,25),(15,16,16,15))):
        frames=poses(ani);retract=poses(ani,1)
        air_data.append(dict(animation=ani,checks=checks,start=1+3*(len(frames)-1),poses=frames,retract=retract))
        stream=[(KEEP,0,0,0)]*8
        fallframes=retract if kind<2 else [KEEP]
        landing=flight(stream,0,0,0xbe66 if kind<2 else 0xa333,fallframes,3)
        stream+=land if kind<2 else [(fighter.animation(26)[0],0,0,0)]*3
        airs.append(add('air-contact-%d'%kind,stream,landing,True,ani,landing_control=LAND_UP if kind<2 else LAND_ANGLE))
    inviso=None
    if slot==8:
        # MKSTAT stat_do_inviso: ANIM_ROBO_INVISO (MK3 special 11) at
        # mframew(2), the poof, sleep 6, then the toggle at reaction_exit.
        turn=fighter.animation(76);assert len(turn)==6
        inviso=add('inviso',[field(p) for p in turn for _ in range(2)]+[field(turn[-1])]*6)
    if slot==1:
        for p in programs[:3]:p['flags']|=32
    if slot in (6,8):programs[0]['animation']=13
    return dict(programs=programs,miss=miss_id,hit=hit[0],block=hit[1],air=airs,air_data=air_data,inviso=inviso)
