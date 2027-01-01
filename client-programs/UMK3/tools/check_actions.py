"""Native attacker timelines on actual AVR: roots, windows, pause and recovery."""
import json,struct
from pathlib import Path
from native_picture import asset_dir
from native_picture import Pictures
OUT=asset_dir()

def exercise(api,symbols,reset,only=None):
    data=json.loads((OUT/'actions.json').read_text());ground_rules=json.loads((OUT/'ground.json').read_text())['fighters'];cases=[]
    from native_fixture import Scene
    scene=Scene(api,symbols)
    def read(n,count=1):return scene.read(n,count)
    def val(n,p=0):return read(n,2)[p]
    def write(n,v):scene.write(n,v)
    def field(probe=False,root_probe=False):
        if probe or root_probe:
            api.command('STEP_INTO');api.command(f'RUN_TO {symbols["mk_input_ready"]//2}');api.wait()
            if probe:write('mk_attack_box',[127]*8)
            if root_probe:
                # A real, in-bounds projectile invokes the winner's native
                # hurt lookup before physics. Its vertical box cannot hit.
                write('mk_projectile',[0,val('mk_fighter',1)+1]);write('mk_projectile_age',[0,10]);write('mk_projectile_flip',[0,0])
                write('mk_projectile_x',struct.pack('<hh',0,(scene.camera()>>16)+160))
                write('mk_projectile_y',struct.pack('<hh',0,-1000))
        api.command('STEP_INTO');api.command(f'RUN_TO {symbols["mk_simulated"]//2}');api.wait()
    def ypos():return struct.unpack('<h',read('mk_prop_y',2))[0]
    def pos():return scene.q16(0)
    def pad(p,k):api.command(f'SET_INPUT {p} {k} 2000')
    guard=symbols['__bss_end']&4095
    api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    pixel_count=0
    def picture(program,mirror,phase_start=0):
        nonlocal pixel_count
        import numpy as np
        graphics=json.loads((OUT/'psx.json').read_text())['fighters'][(1,2,3,5).index(val('mk_fighter'))]
        # Logic runs ahead of the 30 Hz picture: compare with the state it shows.
        drawn=scene.capture();height=drawn.signed('mk_prop_y')
        assert drawn.val('mk_action')==12
        age=drawn.val('mk_action_tick')-1;pose=program['stream'][age][0]
        if program.get('phase_indices') and program['phase_indices'][age] is not None:
            pose=program['phase_ring'][(phase_start+program['phase_indices'][age])%len(program['phase_ring'])]
        if pose==0xfff:pose=0
        assert Pictures.shown(scene)==pose and height==program['post_y'][age]//65536
        offset,w,left,h,top=struct.unpack('<IBbBb',api.memory('SPIRAM',graphics['directory']+pose*8,8))
        def unpack(b,width,height):
            a=np.frombuffer(b,np.uint8).reshape(height,width//2)
            return np.stack((a>>4,a&15),axis=-1).reshape(height,width)
        # Fighter pictures keep one orientation; the renderer mirrors them.
        expected=unpack(api.memory('SPIRAM',offset,w*h//2),w,h)
        if mirror:expected=expected[:,::-1]
        dx=val('mk_shown',1)+(48-w-left if mirror else left)
        # C divides signed elevation toward zero, after integer PS1 position.
        elevation=-height*2;shift=(abs(elevation)//3)*(1 if elevation>=0 else -1)
        dy=38+top-shift
        actual=unpack(api.memory('SPIRAM',val('walk_front')*65536,10240),160,128)
        l,r=max(0,dx),min(160,dx+w);a,b=max(15,dy),min(126,dy+h)
        e=expected[a-dy:b-dy,l-dx:r-dx];mask=e!=0
        # A horizontal square-wave picture can be mostly above the viewport;
        # compare every remaining pixel instead of imposing a standing-size mask.
        if mask.sum()<32 or not np.array_equal(actual[a:b,l:r][mask],e[mask]):
            api.screenshot(OUT/'prop-pixels-failed.png')
            mismatch=np.argwhere(mask&(actual[a:b,l:r]!=e))
            diag={n:list(read(n,c)) for n,c in [('mk_shown',3),('draw_x',4),('draw_y',2),('draw_width',2),('draw_height',2),('draw_address',8),('mk_draw_air',2),('attack_facing',2)]}
            raise AssertionError(('post-physics native pixels',val('mk_fighter'),mirror,age,height,dict(expected=(offset,dx,dy,w,h),opaque=int(mask.sum()),mismatches=len(mismatch),first=mismatch[:5].tolist(),state=diag)))
        pixel_count+=int(mask.sum())
    def prepare(fighter,mirror,gap=112,block=False):
        reset(fighter,mirror)
        if block:
            pad(1,2048)
            for _ in range(8):
                field()
                if val('mk_stance',1)==2:break
            assert val('mk_stance',1)==2
        write('mk_no_repell',[255]) # Motion is checked separately from native body repell.
        write('mk_camera',[48]);write('mk_x',[112,112-gap] if mirror else [0,gap]);write('position_fraction',[0,0])
        write('attack_facing',[int(mirror),int(not mirror)])
    for fighter,record in (zip((1,2,3,5),data['fighters']) if only in (None,'core') else []):
        for mirror in (False,True):
            for gap in ((16,48,112) if fighter==5 else (112,)):
                prepare(fighter,mirror,gap)
                write('mk_action',[12,14]);write('mk_stun',[0,255]);write('mk_launch_height',[0,180]);write('prop_saved',[0]*4)
                trip=max(1,(gap*2-8)//8);program=record['programs'][trip-1 if fighter==5 else 0]
                for age,row in enumerate(program['stream']):
                    p,dx,y,flags=row;before=pos()
                    field(root_probe=True)
                    expected_pose=p
                    if expected_pose==0xfff:expected_pose=0
                    if flags&8:
                        turn=int(mirror)!=int(scene.q16(0)>=scene.q16(1))
                        assert (val('mk_stance')==8)==turn,'reaction_exit must check actual facing before its first stance sleep'
                        if turn:expected_pose=ground_rules[(1,2,3,5).index(fighter)]['states']['8']['poses'][0]&32767
                    assert struct.unpack('<HH',read('mk_collision_frame',4))[0]==expected_pose,(fighter,age,'picture after controlled process visit')
                    root=struct.unpack('<4h',read('mk_collision_root',8))[:2]
                    ground=(117,115,118,113)[(1,2,3,5).index(fighter)]
                    expected_y=0 if flags&8 else y
                    assert root[1]==-ground+expected_y,(fighter,age,'post-process/pre-physics collision Y',root[1],expected_y)
                    if val('mk_action')==0 and not val('mk_native_jump'):
                        assert flags&8,(fighter,mirror,gap,age,'early recovery')
                        assert age==len(program['stream'])-1
                        break
                    if val('mk_native_jump'):
                        assert program['landing_control'] and age>=program['landing']
                    post=program['post_y'][age]//65536
                    assert ypos()==post,(fighter,mirror,gap,age,'post-physics root',ypos(),post)
                    velocity=program['velocities'][age]*(-1 if mirror else 1)
                    expected=scene.integrate(before,velocity)-before
                    assert pos()-before==expected,(fighter,mirror,gap,age,'movement',pos()-before,expected)
                    assert not val('mk_hit_latched')
                else:raise AssertionError((fighter,'miss did not recover'))
                cases.append(dict(fighter=fighter,facing=int(mirror),gap=gap,move='rush miss',fields=age))
            for blocked in ((False,) if fighter==3 else (False,True)):
                prepare(fighter,mirror,112,blocked)
                write('mk_action',[12,0]);write('mk_action_tick',[0,0]);field()
                write('mk_x',[72,47] if mirror else [40,65]);write('position_fraction',[0,0])
                if fighter==3:
                    write('mk_action',[12,14]);write('mk_launch_height',[0,40]);write('mk_stun',[0,255])
                write('mk_action_tick',[7 if fighter==1 else 8 if fighter==5 else 9,0]);contact_x=pos();field()
                assert val('mk_hit_latched')==1,(fighter,mirror,blocked,'rush did not contact')
                branch=record['programs'][record['block' if blocked else 'hit']]
                contact_velocity=branch['velocities'][0]*(-1 if mirror else 1)
                expected=scene.integrate(contact_x,contact_velocity)-contact_x
                assert pos()-contact_x==expected,(fighter,mirror,blocked,'contact retained old rush velocity',pos()-contact_x,expected)
                if fighter==1:
                    before=pos();field();delta=pos()-before
                    assert delta==(0xcccc if blocked else 0x40000)*(1 if mirror else -1),(fighter,mirror,blocked,'native recoil',delta)
                for elapsed in range(160):
                    if not val('mk_action') and not val('mk_native_jump'):break
                    field()
                else:raise AssertionError((fighter,mirror,blocked,'contact recovery stuck'))
                assert not val('mk_jump_height') and not val('mk_prop_ready')
                cases.append(dict(fighter=fighter,facing=int(mirror),blocked=blocked,move='rush contact recovery',program=branch['name']))
        print(f'Native rush motion/windows/recovery passed for fighter {fighter}',flush=True)
    for gap in ((243,255,259) if only in (None,'world') else ()):
        for mirror in (False,True):
            prepare(5,mirror);cam=scene.camera()>>16
            points=[(cam+76+(gap if mirror else 0))<<16,(cam+76+(0 if mirror else gap))<<16]
            scene.place_roots(points);scene.face_players()
            write('mk_action',[12,14]);write('mk_stun',[0,250]);write('mk_launch_height',[0,180]);write('prop_saved',[0]*4)
            trip=(gap-8)//8;program=data['fighters'][3]['programs'][trip-1]
            for age,row in enumerate(program['stream']):
                before=[scene.q16(p) for p in (0,1)]
                velocity=program['velocities'][age]*(-1 if mirror else 1)
                expected=scene.no_repell_step(before,[velocity,0])
                field(root_probe=True)
                assert [scene.q16(p) for p in (0,1)]==expected,(gap,mirror,age,'native cap/physical-step order')
                assert ypos()==program['post_y'][age]//65536,(gap,mirror,age,'distance-selected flight program')
                assert not val('mk_hit_latched')
                if not val('mk_action'):
                    assert row[3]&8 and age==len(program['stream'])-1
                    break
            else:raise AssertionError((gap,mirror,'long flying kick never returned'))
            cases.append(dict(fighter=5,facing=int(mirror),move='native maximum separation and pre-physics overshoot',gap=gap,travel_fields=trip))
    for fighter in ((1,3,5) if only in (None,'fractions') else ()):
        for mirror in (False,True):
            prepare(fighter,mirror);base=65432
            write('mk_jump_fraction',struct.pack('<HH',base,0));write('prop_saved',[0]*4)
            write('mk_action',[12,14]);write('mk_stun',[0,250]);write('mk_launch_height',[0,180])
            record=data['fighters'][(1,2,3,5).index(fighter)]
            if fighter==1:
                field();write('mk_x',[72,47] if mirror else [40,65]);write('position_fraction',[0,0])
                write('mk_action',[12,0]);write('mk_launch_height',[0,0]);write('mk_action_tick',[7,0]);field()
                assert val('mk_hit_latched')
                program=record['programs'][record['hit']]
                expected=base-0x6cccc+0x5199
                assert ypos()==expected//65536 and int.from_bytes(read('mk_jump_fraction',2),'little')==expected&65535
            else:program=record['programs'][26 if fighter==5 else 0]
            for elapsed in range(100):
                age=val('mk_action_tick');row=program['stream'][age]
                pre=row[2]*65536+program['fractions'][age]+base
                landing=age==program['landing'] or bool(row[3]&2 and pre//65536>=0)
                before_fraction=int.from_bytes(read('mk_jump_fraction',2),'little')
                field(root_probe=True)
                if landing:
                    assert not ypos() and int.from_bytes(read('mk_jump_fraction',2),'little')==before_fraction,(fighter,mirror,age,'ground_player lost physical Y fraction')
                    break
                expected=base+program['post_y'][age]
                assert ypos()==expected//65536 and int.from_bytes(read('mk_jump_fraction',2),'little')==expected&65535,(fighter,mirror,age,'fractional post-physics Y')
            else:raise AssertionError((fighter,mirror,'fractional controlled flight never landed'))
            cases.append(dict(fighter=fighter,facing=int(mirror),move='fractional flight entry, physics and native ground_player retention',landing_field=elapsed))
    record=data['fighters'][0];miss=record['programs'][0]
    for scan in ((7,8,13,20,26) if only in (None,'recoil') else ()):
        for mirror in (False,True):
            for blocked in (False,True):
                prepare(1,mirror,112,blocked);write('mk_action',[12,0]);write('prop_saved',[0]*4);field()
                write('mk_x',[72,47] if mirror else [40,65]);write('position_fraction',[0,0]);write('mk_action_tick',[scan,0]);field()
                assert val('mk_hit_latched')
                program=record['programs'][record['block' if blocked else 'hit']]
                cursor=(scan+1)//3;ring=program['phase_ring']
                assert val('mk_skill_tick')==cursor
                assert struct.unpack('<HH',read('prop_saved',4))[0]==miss['collision_poses'][scan],(scan,'recoil held the post-scan picture')
                for age in range(1,13):
                    field(root_probe=True)
                    frame=struct.unpack('<HH',read('mk_collision_frame',4))[0]
                    assert frame==ring[(cursor+(age-1)//2)%len(ring)],(scan,mirror,blocked,age,'native recoil cursor',frame)
                picture(program,mirror,cursor)
                cases.append(dict(fighter=1,facing=int(mirror),move='native ball recoil cursor, hurt frames and sprite pixels',scan=scan,blocked=blocked))
    for p in ((0,1) if only in (None,'recoil') else ()):
        for face in (0,1):
            for delta in (-1,0,1):
                prepare(1,bool(face));t=1-p;base=((scene.camera()>>16)+160)<<16
                points=[0,0];points[p]=base+32768;points[t]=points[p]+delta
                scene.place_roots(points);write('attack_facing',[face,face]);write('prop_saved',[0]*4)
                actions=[14,14];actions[p]=12;write('mk_action',actions)
                ages=[0,0];ages[p]=7;write('mk_action_tick',ages)
                ages[t]=250;ages[p]=0;write('mk_stun',ages)
                before=scene.q16(p);field()
                velocity=-0x40000 if delta>0 else 0x40000
                assert val('mk_hit_latched',p) and scene.q16(p)-before==velocity,(p,face,delta,'recoil followed sprite facing instead of native opponent side',scene.q16(p)-before)
                assert val('mk_skill_step',p)==(1 if delta>0 else 3)
                cases.append(dict(fighter=1,player=p,move='recoil direction uses full native opponent position independently of sprite facing',facing=face,root_difference=delta))
    for fighter,record in (zip((1,2,3,5),data['fighters']) if only in (None,'pixels') else []):
        for mirror in (False,True):
            for target_age in (0,8,14):
                prepare(fighter,mirror)
                write('mk_action',[12,14]);write('mk_stun',[0,255]);write('mk_launch_height',[0,180]);write('prop_saved',[0]*4)
                program=record['programs'][26 if fighter==5 else 0]
                for _ in range(target_age+1):field(root_probe=True)
                picture(program,mirror)
                cases.append(dict(fighter=fighter,facing=int(mirror),move='post-physics native sprite pixels',field=target_age))
    for fighter,record in (zip((1,2,3,5),data['fighters']) if only in (None,'core') else []):
        for kind,air in enumerate(record['air_data']):
            mirror=bool(kind&1);prepare(fighter,mirror)
            write('mk_action',[8+(kind&1),14]);write('mk_stun',[0,255]);write('mk_stance',[4,0])
            write('mk_launch_height',[40,180]);write('jump_dx',[(-24 if mirror else 24) if kind>=2 else 0,0])
            for age in range(21):
                write('mk_launch_height',[40,180])
                field(probe=True)
                checked=read('mk_attack_box',8)!=bytes([127]*8)
                assert checked==(air['start']<=age<=air['checks']),(fighter,kind,age,'active window',checked)
            cases.append(dict(fighter=fighter,kind=kind,move='air active window',start=air['start'],end=air['checks']))
            prepare(fighter,mirror)
            write('mk_x',[72,47] if mirror else [40,65]);write('mk_action',[8+(kind&1),0])
            write('mk_action_tick',[7,0]);write('mk_stance',[4,0]);write('mk_launch_height',[16,0])
            write('jump_dx',[(-24 if mirror else 24) if kind>=2 else 0,0]);field()
            assert val('mk_skill_step')==1 and val('mk_hit_latched'),(fighter,kind,'air contact')
            origin=ypos();x=pos()
            for _ in range(7):
                field();assert ypos()==origin and pos()==x,'air contact pause moved'
            for elapsed in range(100):
                field()
                if not val('mk_action') and not val('mk_native_jump'):break
            else:raise AssertionError((fighter,kind,'air contact did not land'))
            assert not val('mk_jump_height')
            cases.append(dict(fighter=fighter,kind=kind,move='air contact pause/fall/landing'))
        print(f'Native air windows/pause/landing passed for fighter {fighter}',flush=True)
    assert api.memory('SRAM',guard,16)==bytes([165])*16,'controlled action stack guard overwritten'
    return dict(passed=True,cases=cases,opaque_pixels=pixel_count,stack_guard_bytes=16)
