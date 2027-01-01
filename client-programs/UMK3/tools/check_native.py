"""Exercise native multipart collision and victim recovery on the actual AVR."""
import json,struct
from pathlib import Path
from native_picture import asset_dir
from source_geometry import world_hurt,strike_geometry,intersects
OUT=asset_dir()


def exercise(api,symbols,reset,only_fighter=None,getup_case=None):
    if only_fighter==-62:
        from check_paired_projectile import exercise as paired_projectile
        return paired_projectile(api,symbols,reset,pictures=True,fractions=True)
    if only_fighter==-61:
        from check_paired_projectile import exercise as paired_projectile
        return paired_projectile(api,symbols,reset,pictures=True)
    if only_fighter==-60:
        from check_object_flags import exercise as object_flags
        return object_flags(api,symbols,reset,body=True)
    if only_fighter==-59:
        from check_paired_projectile import exercise as paired_projectile
        return paired_projectile(api,symbols,reset)
    if only_fighter==-58:
        from check_object_flags import exercise as object_flags
        return object_flags(api,symbols,reset)
    if only_fighter in (-55,-56,-57):
        from check_air_slam import exercise as air_slam
        return air_slam(api,symbols,reset,smoke=only_fighter==-56,edges=only_fighter==-57)
    if only_fighter==-54:
        from check_clone import exercise as clone
        return clone(api,symbols,reset,edges=True)
    if only_fighter==-53:
        from check_clone import exercise as clone
        return clone(api,symbols,reset)
    if only_fighter==-52:
        from check_clone_view import exercise as clone_view
        return clone_view(api,symbols,reset)
    if only_fighter==-51:
        from check_sky_ice import exercise as sky_ice
        return sky_ice(api,symbols,reset,worlds=True)
    if only_fighter==-50:
        from check_sky_ice import exercise_pixels as sky_ice_pixels
        return sky_ice_pixels(api,symbols,reset)
    if only_fighter==-49:
        from check_sky_ice import exercise as sky_ice
        return sky_ice(api,symbols,reset,edges=True)
    if only_fighter==-48:
        from check_sky_ice import exercise as sky_ice
        return sky_ice(api,symbols,reset)
    if only_fighter==-47:
        from check_projectile_clipping import exercise as clip_projectiles
        return clip_projectiles(api,symbols,reset)
    if only_fighter==-45:
        from check_cast_reentry import exercise as reentry
        return reentry(api,symbols,reset)
    if only_fighter==-44:
        from check_air_cast import exercise_pixels as air_pixels
        return air_pixels(api,symbols,reset)
    if only_fighter==-43:
        from check_air_cast import exercise as air_cast
        return air_cast(api,symbols,reset,edges=True)
    if only_fighter==-42:
        from check_air_cast import exercise as air_cast
        return air_cast(api,symbols,reset)
    if only_fighter==-41:
        from check_liu_bike import exercise as liu_bike
        return liu_bike(api,symbols,reset,edges=True)
    if only_fighter==-40:
        from check_liu_bike import exercise as liu_bike
        return liu_bike(api,symbols,reset)
    if only_fighter==-39:
        from check_priority import exercise as priority
        return priority(api,symbols,reset)
    if only_fighter==-38:
        from check_kano_rules import exercise as kano_rules
        return kano_rules(api,symbols,reset)
    if only_fighter==-37:
        from check_button_clock import exercise as button_clock
        return button_clock(api,symbols,reset)
    if only_fighter==-36:
        from check_collapse import exercise as collapse
        return collapse(api,symbols,reset)
    if only_fighter==-35:
        from check_nocol_casts import exercise as nocol
        return nocol(api,symbols,reset)
    if only_fighter==-34:
        from check_legs import exercise as legs
        return legs(api,symbols,reset,edges='ko')
    if only_fighter==-33:
        from check_legs import exercise as legs
        return legs(api,symbols,reset,edges=True)
    if only_fighter==-32:
        from check_legs import exercise as legs
        return legs(api,symbols,reset)
    if only_fighter==-31:
        from check_bike import exercise as bike
        return bike(api,symbols,reset,edges=True)
    if only_fighter==-30:
        from check_bike import exercise as bike
        return bike(api,symbols,reset)
    if only_fighter==-29:
        from check_third_command_age import exercise as third_age
        return third_age(api,symbols,reset)
    if only_fighter==-28:
        from check_combo_airborne import exercise_flight as combo_flight
        return combo_flight(api,symbols,reset)
    if only_fighter==-27:
        from check_combo_airborne import exercise as combo_airborne
        return combo_airborne(api,symbols,reset)
    if only_fighter==-26:
        from check_native_height import exercise_ground_reactions as height_ground
        return height_ground(api,symbols,reset)
    if only_fighter==-25:
        from check_native_height import exercise as height
        return height(api,symbols,reset)
    if only_fighter==-24:
        from check_air_grounding import exercise_eligibility as cap_eligibility
        return cap_eligibility(api,symbols,reset)
    if only_fighter==-23:
        from check_air_grounding import exercise as cap_ground
        return cap_ground(api,symbols,reset)
    if only_fighter==-22:
        from check_uppercut_wait import exercise as uppercut_wait
        return uppercut_wait(api,symbols,reset)
    if only_fighter==-21:
        from check_terminal_dispatch import exercise as return_guard
        return return_guard(api,symbols,reset,wake=True)
    if only_fighter==-20:
        from check_terminal_dispatch import exercise as terminal_dispatch
        return terminal_dispatch(api,symbols,reset)
    if only_fighter==-19:
        from check_normal_returns import exercise as normal_returns
        return normal_returns(api,symbols,reset)
    if only_fighter==-18:
        from check_swipe_interrupts import exercise as swipe_interrupts
        return swipe_interrupts(api,symbols,reset)
    if only_fighter==-17:
        from check_swipe_pixels import exercise as swipe_pixels
        return swipe_pixels(api,symbols,reset)
    if only_fighter==-16:
        from check_swipe import exercise as swipe
        return swipe(api,symbols,reset)
    if only_fighter==-15:
        from check_block_exits import exercise as block
        return block(api,symbols,reset)
    if only_fighter==-14:
        from check_ken_cancels import exercise as ken
        return ken(api,symbols,reset)
    if only_fighter==-13:
        from check_velocity import exercise as velocity
        return velocity(api,symbols,reset)
    if only_fighter==-46:
        from check_render import exercise as render
        return render(api,symbols,reset,only_logic=True)
    if only_fighter==-12:
        from check_render import exercise as render
        return render(api,symbols,reset)
    if only_fighter==-11:
        from check_motion_details import exercise as motion
        return motion(api,symbols,reset)
    if only_fighter==-10:
        from check_getup import exercise as getup
        return getup(api,symbols,reset,only=getup_case)
    if only_fighter==-9:
        from check_native_run import exercise as run
        return run(api,symbols,reset)
    if only_fighter==-8:
        from check_protection import exercise as protection
        return protection(api,symbols,reset)
    if only_fighter==-7:
        from check_dispatch import exercise as dispatch
        return dispatch(api,symbols,reset)
    if only_fighter==-6:
        from check_reaction_phases import exercise as reactions
        return reactions(api,symbols,reset)
    if only_fighter==-5:
        from check_damage_freeze import exercise as damage
        return damage(api,symbols,reset)
    if only_fighter==-4:
        from check_ground_controls import exercise as controls
        return controls(api,symbols,reset)
    if only_fighter==-3:
        from check_ground import exercise as ground
        return ground(api,symbols,reset)
    if only_fighter==-2:
        from check_idle import exercise as idle
        return idle(api,symbols,reset)
    if only_fighter==-1:
        from check_normal_data import exercise as rules
        return rules(api,symbols,reset)
    meta=json.loads((OUT/'reactions.json').read_text())
    combat=json.loads((OUT/'combat.json').read_text())
    cases=[]
    from native_fixture import Scene
    scene=Scene(api,symbols)
    def read(n,count=1):return scene.read(n,count)
    def val(n,p=0):return read(n,2)[p]
    def write(n,v):scene.write(n,v)
    def field():
        api.command('STEP_INTO');api.command(f'RUN_TO {symbols["mk_simulated"]//2}');api.wait()
    def pad(p,key):api.command(f'SET_INPUT {p} {key} 2000')
    def until(fn,label):
        for _ in range(90):
            field()
            if fn():return
        raise AssertionError(label)
    def signed(n,count):return struct.unpack('<'+'h'*count,read(n,count*2))
    def position():return scene.q16(1)
    def picture(name):
        import numpy as np
        from PIL import Image
        raw=np.frombuffer(api.memory('SPIRAM',val('walk_front')*65536,10240),np.uint8).reshape(128,80)
        pixels=np.stack((raw>>4,raw&15),axis=-1).reshape(128,160)
        p=np.frombuffer(read('walk_palette',16),np.uint8).astype(int)
        rgb=np.stack(((p&7)*255//7,((p>>3)&7)*255//7,(p>>6)*85),axis=-1).astype(np.uint8)
        Image.fromarray(rgb[pixels]).resize((640,512),Image.Resampling.NEAREST).save(OUT/name)
    assert len(combat['fighters'])==len(meta['fighters']),'combat/reaction roster mismatch'
    for record,native in zip(combat['fighters'],meta['fighters']):
        fighter=native['engine_slot']
        if only_fighter is not None and fighter!=only_fighter:continue
        for mirror in (False,True):
            for kind,key in ((0,2),(2,512),(10,(128 if mirror else 64)|256)):
                normal=record['normals'][kind]
                for crouch,height in ((False,0),(True,0),(False,50)):
                    for gap in (25,60):
                        reset(fighter,mirror)
                        write('mk_camera',[48])
                        write('mk_x',[112,0] if mirror else [0,112])
                        if crouch:
                            pad(1,32);until(lambda:val('mk_movement_done',1),'crouch did not settle')
                        pad(0,key);until(lambda:val('mk_action')!=0,'normal did not start')
                        pad(0,0)
                        while val('mk_action_tick')<normal['startup_ticks']:field()
                        write('mk_x',[90,90-gap] if mirror else [20,20+gap])
                        write('position_fraction',[0,0]);write('mk_launch_height',[0,height])
                        field()
                        frame=int.from_bytes(read('mk_collision_frame',4)[2:],'little')
                        root=signed('mk_collision_root',4)[2:]
                        expected=world_hurt(native['bounds'][frame],root,not mirror,normal['flags']&1)
                        actual=signed('mk_hurt_box',8)[4:]
                        assert actual==expected,(fighter,mirror,kind,crouch,height,'hurt',actual,expected)
                        left0,left1,top,w,h,*_=strike_geometry(normal['box'],normal['flags'],normal['reaction'],normal['block_reaction'])
                        x,y=signed('mk_attack_root',4)[:2]
                        left=x+(left1 if mirror else left0)
                        attack=(left,y+top,left+w,y+top+h)
                        assert signed('mk_attack_box',8)[:4]==attack
                        hit=int.from_bytes(read('mk_hits',2),'little')
                        assert bool(hit)==intersects(attack,expected),(fighter,mirror,kind,crouch,height,gap,'overlap',hit,attack,expected)
                        cases.append(dict(fighter=fighter,facing=int(mirror),normal=normal['name'],crouch=crouch,height=height,gap=gap,hit=bool(hit)))
        print(f'Native multipart geometry passed for fighter {fighter}',flush=True)
        # Both hit and block reactions. Faces alternate across moves; the
        # complete attack matrix separately exercises both directions.
        for kind,normal in enumerate(record['normals']):
            mirror=bool(kind&1);back=128 if mirror else 64
            keys=(2,1,512,256,34,back|512,544,288,2,512,back|256,33)
            for blocked in (False,True):
                reset(fighter,mirror)
                write('mk_camera',[48]);write('position_fraction',[0,0])
                write('mk_no_repell',[255]) # Isolate trajectories; corner suite verifies body repell.
                gap=20 if kind in (4,6,7,8,9,11) else 30
                write('mk_x',[72,72-gap] if mirror else [40,40+gap])
                if blocked:
                    pad(1,2048|(32 if kind==10 else 0))
                    until(lambda:val('mk_stance',1) in (2,3),'guard not sampled')
                if kind in (4,6,7,11):scene.duck(field)
                pad(0,keys[kind])
                until(lambda:val('mk_reaction',1)!=0,'native reaction did not start')
                pad(0,0);pad(1,0)
                expected_kind=14+normal['block_reaction'] if blocked else normal['reaction']
                assert val('mk_reaction',1)==expected_kind+1
                # Record the actual native short/tall recipe selected at impact.
                height_at_hit=3-signed('mk_collision_root',4)[3]-native['bounds'][int.from_bytes(read('mk_collision_frame',4)[2:],'little')][1]
                short=height_at_hit<87
                if not blocked and expected_kind==5:short=height_at_hit<108
                if not blocked and expected_kind in (6,7):short=height_at_hit<=108
                recipe=native['reactions'][expected_kind*2+int(short)]
                assert recipe
                start_position=position();last_age=0;expected_position=start_position
                sweep=0
                if expected_kind==17:
                    x=struct.unpack('<4h',read('mk_collision_root',8))[2];r=scene.limits()
                    if (r['right']+319-x if val('attack_facing',1) else x-r['left'])>=83:sweep=0x30000*(-1 if mirror else 1)
                for _ in range(220):
                    camera=val('mk_camera');stopped=val('react_edge',1)&1
                    field()
                    cursor=val('mk_react_age',1)
                    if fighter==1 and kind==4 and not blocked and val('mk_react_elapsed',1)==32:picture('native-uppercut.png')
                    if not val('mk_reaction',1):break
                    if cursor>last_age:
                        desired=expected_position+(0 if stopped else recipe['motion'][cursor][0]*(-1 if mirror else 1))+sweep
                        expected_position=scene.integrate(expected_position,desired-expected_position)
                        assert position()==expected_position,(fighter,kind,blocked,cursor,'native 16.16 pushback',position(),expected_position)
                    last_age=cursor
                else:raise AssertionError((fighter,kind,blocked,'reaction never recovered'))
                if recipe['landing']:
                    touchdown=next(i+1 for i,e in enumerate(recipe['stream'][:recipe['landing']]) if recipe['motion'][i][1]>=0)
                    expected_duration=touchdown+recipe['length']-recipe['landing']
                else:expected_duration=recipe['length']
                assert val('mk_react_elapsed',1)==expected_duration,(fighter,kind,blocked,'reaction duration',val('mk_react_elapsed',1),expected_duration)
                assert position()==expected_position,(fighter,kind,blocked,'final native pushback',position(),expected_position)
                assert not val('mk_guard_stun',1) and not val('mk_launch_height',1)
                cases.append(dict(fighter=fighter,normal=normal['name'],blocked=blocked,reaction=expected_kind,fields=expected_duration))
        print(f'Native victim timing/pushback passed for fighter {fighter}',flush=True)
    # Compare against an independently rendered clean stage at the same camera.
    # At the peak of a native uppercut, the victim is wholly above this region;
    # neither an unshifted body nor stale dirty spans may remain there.
    import numpy as np
    def raster():
        p=np.frombuffer(api.memory('SPIRAM',val('walk_front')*65536,10240),np.uint8).reshape(128,80)
        return np.stack((p>>4,p&15),axis=-1).reshape(128,160)
    def present():
        api.command('STEP_INTO');api.command(f'RUN_TO {symbols["mk_presented"]//2}');api.wait()
    reset(1);write('mk_stage',[6]);write('mk_camera',[48]);write('mk_x',[34,78])
    for _ in range(3):present()
    clean=raster()[20:124,128:160].copy()
    write('mk_x',[40,60]);scene.duck(field);pad(0,34)
    until(lambda:val('mk_reaction',1)!=0,'clip-test uppercut did not connect')
    pad(0,0);write('mk_blood_age',[0,0]);write('mk_x',[0,112]);write('mk_camera',[48]);write('position_fraction',[0,0])
    while val('mk_react_elapsed',1)<32:field()
    for _ in range(2):present()
    picture('native-uppercut-clip.png')
    clean=scene.background()[20:124,128:160]
    assert np.array_equal(clean,raster()[20:124,128:160]),'high-launch clipping left stale actor pixels at the native camera position'
    cases.append(dict(test='offscreen launch clips and restores actor pixels'))
    return dict(passed=True,cases=cases)
