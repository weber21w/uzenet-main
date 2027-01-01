"""Real AVR pad-driven flight, landing and source fixed point movement traces."""
import struct
from source_movement import trajectory,flight,WALK_Q12,BACK_Q12,ANGLE_VELOCITY


def exercise(api,symbols,reset):
    cases=[]
    from native_fixture import Scene
    scene=Scene(api,symbols)
    def read(n,size=2):return scene.read(n,size)
    def val(n,p=0):return read(n)[p]
    def signed_y(p):return struct.unpack('bb',read('mk_native_y'))[p]
    def write(n,v):scene.write(n,v)
    def field():
        api.command('STEP_INTO');api.command(f'RUN_TO {symbols["mk_simulated"]//2}');api.wait()
    def pad(p,k):api.command(f'SET_INPUT {p} {k} 2000')
    def pos(p):return scene.q4(p)
    def until(test):
        for _ in range(12):
            field()
            if test():return
        raise AssertionError('pad action not sampled')
    def clean(f,p,mirror=False):
        reset(f,mirror);write('mk_camera',[48]);write('position_fraction',[0,0]);write('mk_motion_remainder',[0]*4)
        positions=[112,0] if mirror else [0,112]
        if p:positions.reverse()
        write('mk_x',positions);scene.face_players()
        # Keep the other fighter out of contact without altering the jumper.
        actions=[0,0];actions[1-p]=14;write('mk_action',actions)
        stun=[0,0];stun[1-p]=250;write('mk_stun',stun)
        height=[0,0];height[1-p]=180;write('mk_launch_height',height)
    rows=trajectory()
    for slot,fighter in enumerate((1,2,3,5)):
        p=slot&1;mirror=bool(slot&1)
        for direction in (0,-1,1):
            # Leave enough room for either direction, with the victim opposite.
            clean(fighter,p,direction<0 if direction else mirror)
            start=pos(p)
            pad(p,16|(64 if direction<0 else 128 if direction else 0))
            until(lambda:val('mk_native_jump',p))
            first_age=val('mk_movement_step',p)
            assert first_age==1,(fighter,direction,first_age,'initial field skipped')
            # Release/oppose direction in midair: native trajectories cannot steer.
            pad(p,128 if direction<0 else 64)
            for age in range(1,(43 if direction else 46)+1):
                assert val('mk_movement_step',p)==age
                y=rows[age-1] if age<=40 else 0
                assert signed_y(p)==y,(fighter,direction,age,signed_y(p),y)
                assert val('mk_jump_height',p)==max(0,-y*2//3),(fighter,direction,age,'height')
                prefix=(WALK_Q12[slot]<<4) if direction else 0
                expected=(direction*(prefix+ANGLE_VELOCITY*min(age,40)))//8192
                assert pos(p)-start==expected,(fighter,direction,age,pos(p)-start,expected)
                if age>=41:assert val('mk_stance',p)==0
                field()
            assert not val('mk_native_jump',p),'landing did not release movement'
            cases.append(dict(fighter=fighter,player=p,direction=direction,test='every flight/landing field; no steering'))
        # Both velocities, independently checked across six source fields.
        for forward in (True,False):
            clean(fighter,p,mirror)
            # Start away from a boundary so backward movement is unconstrained.
            write('mk_x',[40,72] if not mirror else [72,40])
            write('mk_x',[72,40] if p and not mirror else [40,72] if p else list(read('mk_x')));scene.face_players()
            face=val('mk_x',p)>val('mk_x',1-p)
            direction=(-1 if face else 1)*(1 if forward else -1)
            pad(p,64 if direction<0 else 128)
            until(lambda:val('mk_motion',p)==(2 if forward else 1))
            before=pos(p);rem=int.from_bytes(read('mk_motion_remainder',4)[2*p:2*p+2],'little')
            for _ in range(6):field()
            velocity=(WALK_Q12[slot] if forward else BACK_Q12)<<4
            expected=(rem+direction*velocity*6)//8192
            assert pos(p)-before==expected,(fighter,forward,'walk speed',pos(p)-before,expected)
            cases.append(dict(fighter=fighter,player=p,forward=forward,test='native walking velocity'))
        print(f'Native jump and walking traces passed for fighter {fighter}',flush=True)
    # A directional jumper loses attack buttons near the ground, exactly as
    # MKJOY angle_jump_call specifies. Upright jumps keep their buttons.
    for diagonal in (False,True):
        clean(1,0)
        pad(0,16|(128 if diagonal else 0));until(lambda:val('mk_native_jump'))
        pad(0,0)
        while val('mk_movement_step')<38:field()
        pad(0,2)
        # Direct pad sample still goes through the real conversion and action path.
        until(lambda:int.from_bytes(read('mk_psx_buttons',2),'little')==0x80)
        assert (val('mk_action')==0) if diagonal else (val('mk_action')==8)
        cases.append(dict(diagonal=diagonal,test='late descent air-attack eligibility'))
    # Holding Up repeats after the six-field upright landing, not on touchdown.
    clean(1,0);pad(0,16);until(lambda:val('mk_native_jump'))
    for _ in range(45):field()
    assert val('mk_movement_step')==46
    field();assert not val('mk_native_jump'),'reaction_exit skipped JOY_ENTRY stance sleep'
    field();assert val('mk_native_jump') and val('mk_movement_step')==1
    cases.append(dict(test='held Up waits through landing and the JOY_ENTRY wake before repeat'))
    # ground_player changes only the integer half of Y. Subsequent jumps
    # therefore can land a field earlier; keep that remainder across repeats.
    fraction=flight()[-1]&65535
    for repeat in range(3):
        expected=trajectory(fraction)
        length=len(expected)
        for age in range(1,length+7):
            assert val('mk_movement_step')==age
            assert signed_y(0)==(expected[age-1] if age<=length else 0)
            field()
        fraction=flight(fraction)[-1]&65535
        assert not val('mk_native_jump')
        field();assert val('mk_movement_step')==1 and val('mk_native_jump')
        cases.append(dict(test='repeat preserves native Y fraction',repeat=repeat,flight_fields=length))
    return dict(passed=True,cases=cases)


def interactions(api,symbols,reset):
    """Native airborne state must transfer cleanly into contact and landing."""
    cases=[]
    from native_fixture import Scene
    scene=Scene(api,symbols)
    def read(n,size=2):return scene.read(n,size)
    def val(n,p=0):return read(n)[p]
    def write(n,v):scene.write(n,v)
    def run(label):
        api.command('STEP_INTO');api.command(f'RUN_TO {symbols[label]//2}');api.wait()
    def field():run('mk_simulated')
    def pad(k):api.command(f'SET_INPUT 0 {k} 2000')
    def jump(fighter,direction=0):
        reset(fighter);write('mk_x',[0,112]);write('mk_camera',[48]);pad(16|(128 if direction else 0))
        for _ in range(12):
            field()
            if val('mk_native_jump'):break
        assert val('mk_native_jump')
        pad(0)
    for fighter in (1,2,3,5):
        for angle in (False,True):
            jump(fighter,angle)
            field();field()  # Native Y=-23 cannot be reconstructed from viewport height=15.
            origin=struct.unpack('bb',read('mk_native_y'))[0]
            assert origin==-23
            write('mk_x',[40,65]);write('position_fraction',[0,0])
            write('mk_action',[8,0]);write('mk_action_tick',[7,0]);field()
            assert val('mk_hit_latched') and val('mk_skill_step')==1,(fighter,angle,'air contact')
            assert not val('mk_native_jump'),'base jump continued during air contact pause'
            assert struct.unpack('<h',read('mk_prop_y'))[0]==origin,'contact lost native Y precision'
            for _ in range(7):
                field();assert struct.unpack('<h',read('mk_prop_y'))[0]==origin
            for _ in range(100):
                field()
                if not val('mk_action'):break
            assert not val('mk_action') and not val('mk_jump_height')
            cases.append(dict(fighter=fighter,angle=angle,test='jump transfers exact native Y to contact pause/fall'))
        print(f'Native jump/contact transfer passed for fighter {fighter}',flush=True)
    for key,action,stance in ((2,1,0),(2048,0,2)):
        jump(1)
        while val('mk_movement_step')<40:field()
        pad(key)
        for _ in range(5):
            field()
            if not val('mk_native_jump'):break
        assert not val('mk_native_jump') and val('mk_action')==action and val('mk_stance')==stance
        assert val('mk_movement_step')<46,'landing did not cancel before its recovery ended'
        cases.append(dict(test='landing allows attack/block cancel',key=key))
    for direction in (0,-1,1):
        reset(1);write('mk_x',[64,112] if direction<0 else [0,112])
        pad(16|(64 if direction<0 else 128 if direction else 0))
        for _ in range(12):
            field()
            if val('mk_native_jump'):break
        pad(0)
        samples=0
        while val('mk_native_jump'):
            drawn=scene.capture()
            if not drawn.val('mk_native_jump'):break
            age=drawn.val('mk_movement_step')-1;end=drawn.val('mk_jump_fields')
            if not age:animation,frame=22,0
            elif direction:
                animation=26 if age>=end or direction>0 else 27
                frame=0 if age>=end or age<=3 else 1+((age-4)//3)%7
            else:animation,frame=22,0 if age>=end+3 else 1 if age>=end else 2 if age>=5 else 1
            sequence=Pictures().animation(1,animation);expected=sequence[min(frame,len(sequence)-1)]
            assert Pictures.shown(scene)==expected,(direction,age,Pictures.shown(scene),expected,animation,frame)
            samples+=1
        # The compositor may catch up six simulation fields per presentation.
        assert samples>=6,(direction,samples,"insufficient rendered samples")
        cases.append(dict(test='rendered native jump animation phase',direction=direction,samples=samples))
    return dict(passed=True,cases=cases)
