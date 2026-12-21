"""Native Sonya bicycle-kick process/physics traces.

The intro has instantaneous ANI_ADJUSTXY steps and sans_repell callbacks.
Flattening these as horizontal velocity would move collision roots one wake
late. Keep process-side root changes distinct from subsequent object physics.
"""
import struct
from source_combat import check_executable,part_start,script
from source_geometry import scale


def verify(executable):
    base=check_executable(executable)
    def word(a):return struct.unpack_from('<I',executable,a-base+2048)[0]
    expected={0x80096e50:0x800664fc,
        0x80066540:0x34040002,0x80066548:0x34050001,
        0x80066558:0x3c060003,0x80066568:0x34c63333,
        0x8006656c:0x3c04fffe,0x80066570:0x34844ccd,
        0x80066574:0x3c03ffff,0x8006657c:0x34635ccd,
        0x8004efe4:0xac800010,0x8004efe8:0xac80000c,0x8004eff0:0xac800008,
        0x80066798:0x34c66666,0x800667bc:0x34637334,
        0x80066624:0x284200a3,0x80066674:0x0c00b750,
        0x8006667c:0x0c00aab9,0x800667f4:0x284200bf,0x80066818:0x3406cccc,
        0x80066824:0x34036ccc,0x80066830:0x34100010}
    for a,v in expected.items():assert word(a)==v,(hex(a),hex(word(a)),hex(v))
    ground=struct.unpack_from('<h',executable,0x80095e26-base+2048)[0]
    assert ground==121
    return dict(ground=ground,entry='0x800664fc',instructions={hex(a):hex(v) for a,v in expected.items()},
        travel=dict(vx=0x33333,vy=-0x1b333,gravity=-0xa333,global_height_limit=163),
        paired=dict(vx=0x26666,vy=-0x28ccc,gravity=0,max_rising_sleeps=32,global_height_limit=190,
            next_vx=0xcccc,next_vy=0x6ccc,next_sleeps=16),
        post_release='MOVES.H R_A10_BIKE1 -> MKREACT a10_r_table[1] -> r_post_bike; not r_bike_kicked(Liu)')


def intro(fighter,flipped=False):
    pos=part_start(fighter,66,0);records=[];x=y=0;dx=dy=0;repell=0
    for _ in range(64):
        v=fighter.u32(pos);pos+=4
        if v==0:return dict(fields=records,x=x,y=y,next_cursor=pos)
        if v==6:
            callback=fighter.u32(pos);pos+=4
            assert callback==6,'unhandled bicycle intro animation callback'
            repell=3
        elif v==4:
            xx,yy=struct.unpack('<hh',fighter.data[pos:pos+4]);pos+=4
            dx+=scale(xx,80)*(-1 if flipped else 1);dy+=scale(yy,85)
        elif v>15:
            x+=dx;y+=dy
            records.append(dict(pose=v,x=x,y=y,instant_dx=dx,instant_dy=dy,no_repell=repell))
            records.append(dict(pose=v,x=x,y=y,instant_dx=0,instant_dy=0,no_repell=0))
            dx=dy=repell=0
        else:raise ValueError(('unhandled bicycle intro command',v))
    raise ValueError('unterminated bicycle intro')


def miss(fighter,fraction=0,flipped=False):
    """Source process/physics records, including initial six-field root edits.

    Y is relative to the fighter's integer p_ganiy. Limits use global ground,
    and X root writes precede gravity/object integration. Runtime packing lives in bike_assets.py.
    """
    assert 0<=fraction<=65535
    native=verify(fighter.executable);r=intro(fighter,flipped);fields=[]
    x=0;y=fraction;vx=vy=g=0;pose=r['fields'][0]['pose'];sign=-1 if flipped else 1
    cycle=fighter.animation(66,part=1);cursor=0;count=1
    def row(stage,picture,collision,dx=0,dy=0,active=False,nocol=False,repell=0):
        nonlocal x,y,vy,pose
        x+=dx*65536;y+=dy*65536;prex=x;prey=y
        vy+=g;x+=vx;y+=vy;pose=picture
        fields.append(dict(stage=stage,pose=picture,collision=collision,
            instant_dx=dx,instant_dy=dy,x=prex,y=prey,vx=vx,vy=vy,gravity=g,
            post_x=x,post_y=y,active=active,no_collision=nocol,no_repell=repell))
    for f in r['fields']:row('intro',f['pose'],pose,f['instant_dx'],f['instant_dy'],repell=f['no_repell'])
    vx=sign*native['travel']['vx'];vy=native['travel']['vy'];g=native['travel']['gravity']
    row('rise-entry',pose,pose,nocol=True)
    def animate():
        nonlocal cursor,count
        count-=1
        if count:return pose
        picture=cycle[cursor%len(cycle)];cursor+=1;count=4
        return picture
    while True:
        collision=pose;picture=animate()
        # global ground_y - integerY equals the original character ground
        # offset minus the integer displacement from its own p_ganiy.
        done=native['ground']-(y>>16)>=native['travel']['global_height_limit']
        if done:g=0x8800;count=1
        row('rise-exit' if done else 'rise',picture,collision,active=True,nocol=not done,repell=3)
        if done:break
        assert len(fields)<80,'bicycle ascent did not reach native floor-relative limit'
    rise_exit=len(fields)-1
    while y>>16<0:
        collision=pose;picture=animate();row('fall',picture,collision,repell=3)
        assert len(fields)<200,'bicycle miss did not land'
    # The miss calls reaction_exit directly after flight_call. Unlike the
    # blocked/hit branches, it never calls jump_up_land_jsrp. Its final
    # callback/anirate runs before the immediate JOY_ENTRY transfer.
    terminal_pose=animate();vx=vy=g=0;y&=65535;landing=len(fields)
    return dict(fields=fields,rise_exit=rise_exit,landing=landing,
        return_wake=len(fields),terminal_pose=terminal_pose,terminal_y=y,
        fraction=fraction,flipped=flipped,
        authority='MKPROP prop_sonya_bike_kick; MKUTIL flight_call; MOVES reaction_exit; MKANI mframew/init_anirate/next_anirate')


def capture(fighter,victim,age,owner_fraction=0,victim_fraction=0,flipped=False,owner_first=True):
    """Source capture through R_A10_BIKE release; actor/victim native roots.

    Native actors precede MKREPELL. bike_hit_call writes victim->oxvel, but
    its requested p*_xvel remains zero after stop_him; repell re-applies it
    before global integration. Record that distinction explicitly.
    Victim flight after the release field is a separate native reaction.
    """
    trajectory=miss(fighter,owner_fraction,flipped);entry=trajectory['fields'][age]
    assert entry['active'],'capture requires a real rising strike wake'
    native=verify(fighter.executable);sign=-1 if flipped else 1
    cycle=fighter.animation(66,part=1);stumble=victim.animation(32,part=1)
    cursor=(age-7+3)//4;pose=cycle[cursor%len(cycle)];cursor+=1
    victim_pose=stumble[0];v_cursor=1;count=1
    x=entry['x'];y=entry['y']-native['ground']*65536
    tx=(x//65536+sign*48)*65536;ty=-(victim.ground+3)*65536+victim_fraction
    vx=sign*native['paired']['vx'];vy=native['paired']['vy'];actual_vx=0
    target_vy=vy;target_request=0;target_gravity=0;rows=[];down=None
    def row(wake,stage,match=False,smack=False):
        nonlocal x,y,tx,ty,actual_vx,target_vy
        copied=actual_vx if match else 0
        pre=(x,y,tx,ty)
        target_vy+=target_gravity
        x+=vx;y+=vy;tx+=target_request;ty+=target_vy;actual_vx=vx
        rows.append(dict(wake=wake,stage=stage,owner_pose=pose,victim_pose=victim_pose,
            owner_x=pre[0],owner_y=pre[1],victim_x=pre[2],victim_y=pre[3],
            owner_post_x=x,owner_post_y=y,victim_post_x=tx,victim_post_y=ty,
            owner_request_vx=vx,victim_request_vx=target_request,
            victim_direct_vx=copied,owner_vy=vy,victim_vy=target_vy,
            victim_gravity=target_gravity,matched=match,smack=smack))
    row(0,'capture')
    for wake in range(1,50):
        tx=x+sign*38*65536;ty=y-27*65536;target_vy=vy
        count-=1
        if not count:
            pose=cycle[cursor%len(cycle)];cursor+=1;count=4
            victim_pose=stumble[v_cursor%len(stumble)];v_cursor+=1
        if down is None and (- (y>>16)>native['paired']['global_height_limit'] or wake==32):
            down=wake;vx=sign*native['paired']['next_vx'];vy=native['paired']['next_vy'];target_vy=vy
        release=down is not None and wake==down+native['paired']['next_sleeps']
        if release:
            pose=script(fighter,66,2,4)[0][0]
            if owner_first:
                target_request=sign*0x33333;target_vy=-0x51999;target_gravity=0x8800
                if ty>>16>-(victim.ground+3):ty=-(victim.ground+3)*65536+(ty&65535)
        row(wake,'release' if release else 'descend' if down is not None else 'rise',True,(wake-1)%7==0)
        if release:break
    else:raise ValueError('native capture did not release')
    return dict(capture_age=age,owner_first=owner_first,
        rise_sleeps=down,release_wake=rows[-1]['wake'],fields=rows,
        target_release_delay=int(not owner_first),
        target_release_reaction='R_A10_BIKE1/r_post_bike',
        target_release_flight=dict(vx=sign*0x33333,vy=-0x51999,gravity=0x8800,animation=30,rate=5),
        authority='MKPROP bike_hit/bike_hit_call; MKSLAM flipped_pause; MKREPELL stuff_a6a7; MKINIT post-dispatch physics; MKREACT r_post_bike')


def blocked(fighter,age,fraction=0,flipped=False):
    """Native blocked bicycle flight, retaining the live animation cursor."""
    original=miss(fighter,fraction,flipped);entry=original['fields'][age]
    assert entry['active'],'block requires a real rising strike wake'
    y=entry['y'];clamped=y>>16>0
    if clamped:y&=65535
    x=entry['x'];pose=entry['collision'];cycle=fighter.animation(66,part=1)
    cursor=(age-7+3)//4;count=1;vy=-0x51999;g=0x6ccc;rows=[]
    def row(stage,picture,collision):
        nonlocal y,vy,pose
        before=y;vy+=g;y+=vy;pose=picture
        rows.append(dict(stage=stage,pose=picture,collision=collision,
            x=x,y=before,post_x=x,post_y=y,vx=0,vy=vy,gravity=g,
            no_collision=stage!='landing',active=False))
    def animate():
        nonlocal count,cursor
        count-=1
        if count:return pose
        picture=cycle[cursor%len(cycle)];cursor+=1;count=4;return picture
    row('block-entry',pose,pose)
    while y>>16<0:
        collision=pose;row('block-flight',animate(),collision)
        assert len(rows)<120,'blocked bicycle did not land'
    animate();y&=65535;vy=g=0;land=len(rows);jump=fighter.animation(22)
    for picture in (jump[1],)*3+(jump[0],)*3:row('landing',picture,pose)
    return dict(contact_age=age,clamped_underground_start=clamped,
        fields=rows,landing=land,return_wake=len(rows),
        authority='MKPROP bike_hit block branch; MKUTIL flight/flight_call; MKANI init_anirate4; MKSTAT jump_up_land_jsrp')
