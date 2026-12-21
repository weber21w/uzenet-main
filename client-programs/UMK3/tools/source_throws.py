"""MKSLAM paired throws, including MKANI OFFSET_XY and native victim flight.

The attacker and the victim use their own character heaps. Do not substitute
MK1 throw pictures, fixed damage, or a generic fall for the paired animation.
"""
from source_combat import part_start,check_executable,script

KEEP=0x7fff
VICTIM_ANIM=(38,42,39,51,45,46,43,52)  # ochar_slammed_anis: ANIM_FB_* of each attacker
FLIGHT=1
DAMAGE=2
MATCH=8


def frames(fighter,ani,part,retain_offsets=True):
    """Read throw scripts, retaining each image's flip and native root offset."""
    pos=part_start(fighter,ani,part);flip=0;offset=None;result=[]
    for _ in range(128):
        v=fighter.u32(pos);pos+=4
        if not v:return result,flip
        if v==2:flip^=1
        elif v==3:pos+=4  # ANI_ADJUSTX: Smoke's grab steps in; the port keeps the root.
        elif v==10:
            import struct
            x,y=struct.unpack('<hh',fighter.data[pos:pos+4]);pos+=4
            offset=(int(x*80/100),int(y*85/100))
        elif v>15:
            result.append((v,flip,offset))
            if not retain_offsets:offset=None
        else:raise ValueError(('Unsupported throw animation command',ani,part,v))
    raise ValueError('Unterminated throw script')


def recipes(attacker,victim,slot):
    if slot==4:return arm_throw(attacker,victim)
    if slot==5:return robo2_slam(attacker,victim)
    if slot==6:return swat_slam(attacker,victim)
    if slot==7:return swat_slam(attacker,victim,7,3,3,False)
    a0,_=frames(attacker,35,0);a1,_=frames(attacker,35,1);a2,aflip=frames(attacker,35,2)
    v0,vflip=frames(victim,VICTIM_ANIM[slot],0)
    v1,_=frames(victim,VICTIM_ANIM[slot],1)
    commands,_=frames(victim,VICTIM_ANIM[slot],0,False)
    assert len(a1)==len(v0) and all(o is not None for _,_,o in v0)
    rows=[];ap=a0[0][0];vp=KEEP;axflip=0;vf=1;x=32767;y=0
    def append(n,flags=0):
        rows.append((ap,axflip,vp,vf,x,y,flags))
        rows.extend([(ap,axflip,vp,vf,x,y,flags&~MATCH)]*(n-1))
    for ap,axflip,_ in a0:append(3)
    append(3)
    for k,((ap,axflip,_),(vp,f,(ox,oy))) in enumerate(zip(a1,v0)):
        vf=1^f;x=(-ox if vf else ox)*8
        y=victim.ground-attacker.ground+oy
        append(8 if slot==1 and k==0 else 3 if slot==3 else 4,MATCH if commands[k][2] is not None else 0)
    release=len(rows)
    # After the terminating double_next_a9 both cursors point at part 2.
    if slot==0:
        ap,axflip,_=a2[0];append(16)
        for ap,axflip,_ in a2[1:]:append(8)
    elif slot==1:
        append(12);ap,axflip,_=a2[0];append(5)
    else:
        append(10 if slot==3 else 16)
        for ap,axflip,_ in a2:append(3 if slot==3 else 8)
    owner_end=len(rows)
    # Flatten flight independently, since the owner may recover first.
    vx,vy,g=((0x80000,-0xd999,0x5199),(0x4cccc,-0x51999,0x8800),
             (0x66666,0,0x5199),(0x66666,0,0x5199))[slot]
    flight_parameters=(vx,vy,g)
    direction=-1 if x<0 else 1
    startx=x;starty=min(y,0)<<16;xx=0;yy=starty
    lastvp=vp;flight=[];motion=[]
    for n in range(128):
        vy+=g;yy+=vy;xx+=direction*vx
        # flight_call sleeps before next_anirate displays its first image.
        if slot!=1 and n:lastvp=v1[min((n-1)//6,len(v1)-1)][0]
        flight.append((lastvp,vf,startx+(xx//8192),yy>>16,FLIGHT))
        motion.append(((startx<<13)+xx,yy&65535))
        if yy>>16>=0:break
    else:raise ValueError('Throw flight did not land')
    land=release+len(flight)
    for vp0,_,_ in frames(victim,30,1)[0]:flight.extend([(vp0,vf,flight[-1][2],0,0)]*3)
    flight.extend([flight[-1]]*4)
    getup=release+len(flight)
    for vp0,t,dx,f in script(victim,33,0,4):
        assert not dx and not f
        flight.extend([(vp0,vf,flight[-1][2],0,0)]*t)
    flight=flight[:-2]
    total=max(owner_end,release+len(flight))
    rows.extend([rows[-1]]*(total-len(rows)))
    for n,(vp0,vf0,x0,y0,flags) in enumerate(flight,release):
        ap,af,_,_,_,_,_=rows[n]
        rows[n]=(ap,af,vp0,vf0,x0,y0,flags|(DAMAGE if n==land else 0))
    # Remaining owner-only recovery holds the landed victim in its last pose.
    for n in range(release+len(flight),total):
        ap,af,*_=rows[n];vp0,vf0,x0,y0,_=flight[-1]
        rows[n]=(ap,af,vp0,vf0,x0,y0,0)
    if slot==1:
        rows=[(*r[:-1],r[-1]|(4 if n>=17 else 0)) for n,r in enumerate(rows)]
    native_motion=[(r[4]<<13 if r[4]!=32767 else 0x7fffffff,0) for r in rows]
    native_motion[release:release+len(motion)]=motion
    assert total<255 and all(-32768<=r[4]<=32767 for r in rows)
    return dict(animation=VICTIM_ANIM[slot],release=release,owner_end=owner_end,
        land=land,getup=getup,victim_end=release+len(flight),length=total,
        damage=25 if slot==1 else 24,stream=rows,motion=native_motion,flight=flight_parameters,no_repell=64)


def arm_parts(fighter):
    """Sektor's mechanical arm is a slave object matched to his held picture.

    ANI_SLSLEEP shows one arm picture per sleep; the throwing part shows one
    with SLANI, then repeats the body picture between two a10 callbacks.
    """
    pos=part_start(fighter,35,1);parts=[[]];code=None;body=fighter.animation(35)[-1]
    while len(parts)<4:
        code=fighter.u32(pos);pos+=4
        if not code:parts.append([]);continue
        if code==6:
            callback=fighter.u32(pos);pos+=4;assert callback in (18,19)
        elif code in (11,12,14):
            arm=fighter.u32(pos);pos+=4;assert arm>15
            if code!=11:parts[-1].append((body,arm))
        else:assert code==body,hex(code)
    assert [len(p) for p in parts[:3]]==[4,8,8]
    return parts[:3]


def arm_throw(attacker,victim):
    """MKSLAM robo1_slam and thrown_by_robo -> common_slam(0x20)."""
    out,swing,retract=arm_parts(attacker)
    v0,vflip=frames(victim,VICTIM_ANIM[4],0);commands,_=frames(victim,VICTIM_ANIM[4],0,False)
    assert len(v0)==len(swing)==8 and all(o is not None for _,_,o in v0)
    rows=[(p,0,KEEP,1,32767,0,0) for p in attacker.animation(35)]
    rows+=[(p,0,KEEP,1,32767,0,0) for p in out for _ in range(2)]
    for k,(p,(vp,f,(ox,oy))) in enumerate(zip(swing,v0)):
        vf=1^f;x=(-ox if vf else ox)*8;y=victim.ground-attacker.ground+oy
        for n in range(3):rows.append((p,0,vp,vf,x,y,MATCH if not n and commands[k][2] is not None else 0))
    release=len(rows);assert release==36 # throws.inc ArmSound plays the arm-in sound here.
    owner=[p for p in retract for _ in range(3)];owner_end=release+len(owner)
    # ground_slammed_init shows the first floor picture and costs the damage.
    floor=[p for p,_,_,_ in script(victim,30,1,1)]
    vx,vy,g=0x26666,-0x51999,0x6ccc;flight_parameters=(vx,vy,g)
    direction=-1 if x<0 else 1;xx=yy=0;flight=[];motion=[]
    while True:
        n=len(flight);vy+=g;yy+=vy;xx+=direction*vx
        pose=floor[0 if not n else min(1+(n-1)//4,len(floor)-1)]
        flight.append((pose,vf,x+xx//8192,yy>>16,FLIGHT|(0 if n else DAMAGE)))
        motion.append(((x<<13)+xx,yy&65535))
        if yy>>16>=0:break
        assert n<100
    land=release+len(flight);end=flight[-1][2]
    for p,_,_,_ in script(victim,30,1,1):flight+=[(p,vf,end,0,0)]*3
    flight+=[flight[-1]]*4;getup=release+len(flight)
    for p,t,dx,f in script(victim,33,0,4):
        assert not dx and not f
        flight+=[(p,vf,end,0,0)]*t
    flight=flight[:-2];victim_end=release+len(flight);total=max(owner_end,victim_end);assert total<255
    owner+=[owner[-1]]*(total-owner_end);flight+=[(*flight[-1][:4],0)]*(total-victim_end)
    rows+=[(p,0,*r) for p,r in zip(owner,flight)]
    native_motion=[(r[4]<<13 if r[4]!=32767 else 0x7fffffff,0) for r in rows]
    native_motion[release:release+len(motion)]=motion
    return dict(animation=VICTIM_ANIM[4],release=release,owner_end=owner_end,land=land,getup=getup,
        victim_end=victim_end,length=total,damage=32,stream=rows,motion=native_motion,
        flight=flight_parameters,no_repell=64)


def common_slam(victim,release,x,vf,damage_first=True):
    """MKSLAM common_slam: ground_slammed_init's floor pictures at rate 4,
    flight(SCX(0x30000),-SCY(0x60000),SCY(0x8000)), then land_on_my_back."""
    floor=[p for p,_,_,_ in script(victim,30,1,1)]
    vx,vy,g=0x26666,-0x51999,0x6ccc
    direction=-1 if x<0 else 1;xx=yy=0;flight=[];motion=[]
    while True:
        n=len(flight);vy+=g;yy+=vy;xx+=direction*vx
        pose=floor[0 if not n else min(1+(n-1)//4,len(floor)-1)]
        flight.append((pose,vf,x+xx//8192,yy>>16,FLIGHT|(0 if n else DAMAGE)))
        motion.append(((x<<13)+xx,yy&65535))
        if yy>>16>=0:break
        assert n<100
    land=release+len(flight);end=flight[-1][2]
    for p,_,_,_ in script(victim,30,1,1):flight+=[(p,vf,end,0,0)]*3
    flight+=[flight[-1]]*4;getup=release+len(flight)
    for p,t,dx,f in script(victim,33,0,4):
        assert not dx and not f
        flight+=[(p,vf,end,0,0)]*t
    return flight[:-2],motion,land,getup,(0x26666,-0x51999,0x6ccc)


def swat_slam(attacker,victim,slot=6,grab_sleep=2,rate=4,part2=True):
    """MKSLAM sw_slam: grab_animation(4), sleep 2, double_mframew(4), then
    xfer_to_thrown(thrown_by_swat = thrown_by_lia = common_slam(32)), sleep
    10 and mframew(8) of the owner's last part. smoke_slam is the same with
    sleep 3 and double_mframew(3), and stands after the sleep 10 (thrown_by_smoke
    = thrown_by_tusk = thrown_by_lia)."""
    a0,_=frames(attacker,35,0);a1,_=frames(attacker,35,1);a2,_=frames(attacker,35,2)
    v0,_=frames(victim,VICTIM_ANIM[slot],0);commands,_=frames(victim,VICTIM_ANIM[slot],0,False)
    assert len(a1)==len(v0) and all(o is not None for _,_,o in v0)
    rows=[(ap,af,KEEP,1,32767,0,0) for ap,af,_ in a0 for _ in range(4)]
    rows+=[rows[-1]]*grab_sleep
    for k,((ap,af,_),(vp,f,(ox,oy))) in enumerate(zip(a1,v0)):
        vf=1^f;x=(-ox if vf else ox)*8;y=victim.ground-attacker.ground+oy
        for n in range(rate):rows.append((ap,af,vp,vf,x,y,MATCH if not n and commands[k][2] is not None else 0))
    release=len(rows)
    owner=[(ap,af) for ap,af in [a1[-1][:2]]*10+([(p,f) for p,f,_ in a2 for _ in range(8)] if part2 else [])]
    owner_end=release+len(owner)
    flight,motion,land,getup,flight_parameters=common_slam(victim,release,x,vf)
    victim_end=release+len(flight);total=max(owner_end,victim_end);assert total<255
    owner+=[owner[-1]]*(total-owner_end);flight+=[(*flight[-1][:4],0)]*(total-victim_end)
    rows+=[(p,f,*r) for (p,f),r in zip(owner,flight)]
    native_motion=[(r[4]<<13 if r[4]!=32767 else 0x7fffffff,0) for r in rows]
    native_motion[release:release+len(motion)]=motion
    return dict(animation=VICTIM_ANIM[slot],release=release,owner_end=owner_end,land=land,getup=getup,
        victim_end=victim_end,length=total,damage=32,stream=rows,motion=native_motion,
        flight=flight_parameters,no_repell=64)


def robo2_slam(attacker,victim):
    """MKSLAM robo2_slam and thrown_by_robo2.

    grab_animation(3) shows part 0 (ANI_ADJUSTX 6 before each picture), sleeps
    4, then jumps away at SCX(0x20000) with yvel -SCY(0x180000), gravity
    SCY(0x1a000). double_next_a9 steps both scripts every 4 fields while the
    victim follows the owner; landing is ganiy+SCY(0x10). The victim then
    falls from thrown_by_robo2 (flight -SCX(0x30000),-SCY(0xa0000),SCY(0x8000)).
    owner_y/owner_dx give the owner's own jump per row for the runtime.
    """
    pos=part_start(attacker,35,0);grab=[];dx=0
    while True:
        v=attacker.u32(pos);pos+=4
        if not v:break
        if v==3:dx+=attacker.u32(pos);pos+=4;continue
        assert v>15;grab.append((v,int(dx*80/100)))
    assert len(grab)==3
    a1,_=frames(attacker,35,1);v0,vflip=frames(victim,VICTIM_ANIM[5],0)
    assert len(a1)==len(v0)==7 and all(o is not None for _,_,o in v0)
    rows=[];owner_y=[];owner_dx=[]
    for ap,step in grab:
        for _ in range(3):rows.append((ap,0,KEEP,1,32767,0,0));owner_y.append(0);owner_dx.append(step)
    for _ in range(4):rows.append((*rows[-1][:6],0));owner_y.append(0);owner_dx.append(owner_dx[-1])
    vy,g,vx=-0x146666,0x161ec,0x19999;yy=0;xx=0;n=0
    while True:
        k=min(n//4,6);ap,af,_=a1[k];vp,f,(ox,oy)=v0[k]
        vf=1^f;x=(-ox if vf else ox)*8;y=victim.ground-attacker.ground+oy
        vy+=g;yy+=vy;xx-=vx
        # stick_him_with_me: the victim follows the jumping owner every field.
        rows.append((ap,af,vp,vf,x,y+(yy>>16),MATCH))
        owner_y.append(yy>>16);owner_dx.append(owner_dx[-1]+(xx>>16)*8//8)
        n+=1
        if yy>>16>=13:break
        assert n<64
    release=len(rows);owner=[rows[-1][0]]*14;owner_end=release+len(owner)
    # thrown_by_robo2: find_ani_part2(ANIM_KDOWN), damage 0x1a, then flight.
    kdown=[p for p,_,_,_ in script(victim,30,1,1)]
    vx2,vy2,g2=0x26666,-0x88000,0x6ccc;flight_parameters=(vx2,vy2,g2)
    x=rows[-1][4];y0=rows[-1][5];direction=-1 if x<0 else 1;xx=0
    yy=min(y0,0)<<16;flight=[];motion=[]  # ground_player before the flight
    while True:
        n=len(flight);vy2+=g2;yy+=vy2;xx+=direction*vx2
        pose=kdown[0 if not n else min(1+(n-1)//4,len(kdown)-1)]
        flight.append((pose,vf,x+xx//8192,yy>>16,FLIGHT|(0 if n else DAMAGE)))
        motion.append(((x<<13)+xx,yy&65535))
        if yy>>16>=0 and n:break
        assert n<100
    land=release+len(flight);end=flight[-1][2]
    for p in kdown:flight+=[(p,vf,end,0,0)]*3
    flight+=[flight[-1]]*4;getup=release+len(flight)
    for p,t,dx_,f in script(victim,33,0,4):
        assert not dx_ and not f
        flight+=[(p,vf,end,0,0)]*t
    flight=flight[:-2];victim_end=release+len(flight);total=max(owner_end,victim_end);assert total<255
    owner+=[owner[-1]]*(total-owner_end);flight+=[(*flight[-1][:4],0)]*(total-victim_end)
    rows+=[(p,0,*r) for p,r in zip(owner,flight)]
    owner_y+=[0]*(total-len(owner_y));owner_dx+=[owner_dx[-1]]*(total-len(owner_dx))
    native_motion=[(r[4]<<13 if r[4]!=32767 else 0x7fffffff,0) for r in rows]
    native_motion[release:release+len(motion)]=motion
    return dict(animation=VICTIM_ANIM[5],release=release,owner_end=owner_end,land=land,getup=getup,
        victim_end=victim_end,length=total,damage=26,stream=rows,motion=native_motion,
        flight=flight_parameters,no_repell=64,owner_y=owner_y,owner_dx=owner_dx)


def verify(executable):
    check_executable(executable)
    return dict(authority='UMK3 source',source=['MKJOY.C:JOY_LO_PUNCH/toss_check',
        'MKSLAM.C:body_slam_init/kano_slam/sz_slam/sonya_slam/lk_slam/robo1_slam/common_slam',
        'MKSLAM.C:thrown_by_*/xfer_to_thrown','MKSLAM.H:thrown_by_lk',
        'MKANI.C:double_next_a9/ANI_OFFSET_XY','MKREACT.C:land_on_my_back/gup2'],
        range_native=51,wall_clearance_native=91,
        limitations='Native independent released-victim visits, retained fractions and pre/post-physics flight. Held-victim interruption interactions, CPU counter-throws, throw grunts and screen shake still need audit.')
