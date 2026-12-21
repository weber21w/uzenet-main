"""Check real input against recovered startup, contact, and recovery timelines."""
import json
from pathlib import Path

OUT=Path(__file__).resolve().parents[1]/'build/actors'


def exercise(api,symbols,reset,edges_only=False):
    data=json.loads((OUT/'combat.json').read_text())
    cases=[]
    original_reset=reset
    def reset(*args,**kwargs):
        original_reset(*args,**kwargs)
        write('mk_no_combos',[1]) # Isolate the source's no-combos normal recovery paths.
    from native_fixture import Scene
    scene=Scene(api,symbols)
    def read(name,n=1):return scene.read(name,n)
    def value(name,n=1):return int.from_bytes(read(name,n),'little')
    def write(name,values):scene.write(name,values)
    def field():
        api.command('STEP_INTO');api.command(f'RUN_TO {symbols["mk_simulated"]//2}');api.wait()
    def pad(player,key):api.command(f'SET_INPUT {player} {key} 2000')
    def position():return scene.q4(0)
    for fighter,record in zip(() if edges_only else (1,2,3,5),data['fighters']):
        for mirror in (False,True):
            back=128 if mirror else 64
            buttons=(2,1,512,256,34,back|512,544,288,2,512,back|256,33)
            for kind,(normal,key) in enumerate(zip(record['normals'],buttons)):
                # Whiff, unblocked hit, block. Exercise each native fighter's
                # different retraction count, not just a shared duration.
                for outcome in (0,1,2):
                    reset(fighter,mirror)
                    near=kind in (4,6,7,8,9,11)
                    gap=112 if outcome==0 else 20 if near else 30
                    # Close substitutions still need to be selected when the
                    # victim is moved away immediately after action entry.
                    initial_gap=29 if outcome==0 and kind in (8,9) else gap
                    x0=112 if mirror else 0
                    x1=112-initial_gap if mirror else initial_gap
                    write('mk_x',[x0,x1]);write('position_fraction',[0,0])
                    if outcome==2:
                        pad(1,2048|(32 if kind==10 else 0))
                        for _ in range(16):
                            field()
                            if read('mk_stance',2)[1] in (2,3):break
                        else:raise AssertionError('Block was not sampled')
                    if kind in (4,6,7,11):scene.duck(field)
                    before=position()
                    pad(0,key)
                    for _ in range(16):
                        field()
                        if value('mk_action'):break
                    else:raise AssertionError((fighter,kind,'attack was not sampled'))
                    assert value('mk_strike_kind')==kind,(fighter,mirror,outcome,kind,value('mk_strike_kind'))
                    assert value('mk_action_tick')==1
                    if outcome==0 and kind in (8,9):
                        write('mk_x',[read('mk_x')[0],0 if mirror else 112])
                    # Release directions/attacks once sampled; no punch chains.
                    pad(0,0)
                    first_contact=None;last_age=1;ages=[1]
                    for _ in range(130):
                        before_height=-int.from_bytes(read('mk_prop_y',4)[2:4],'little',signed=True) if kind==4 else 0
                        field()
                        age=value('mk_action_tick');ages.append(age)
                        contacted=value('mk_hits',2)>0 or int.from_bytes(read('mk_blocks',4)[2:],'little')>0
                        if contacted and first_contact is None:first_contact=age-1
                        # The terminal wake exits without another displayed field
                        # or action-clock increment (all native normal programs).
                        assert age==last_age+1 or age==last_age and not value('mk_action') or kind==4 and age==last_age==normal['lengths'][outcome]-4 and before_height>68,(fighter,kind,outcome,'nonconsecutive action age',ages)
                        last_age=age
                        if not value('mk_action'):break
                    else:raise AssertionError((fighter,kind,outcome,'normal never recovered'))
                    if outcome:
                        assert first_contact==normal['startup_ticks'],(fighter,mirror,kind,outcome,'contact',first_contact,normal['startup_ticks'])
                        hit=int.from_bytes(read('mk_hits',4)[:2],'little')
                        block=int.from_bytes(read('mk_blocks',4)[2:],'little')
                        assert (hit,block)==((1,0) if outcome==1 else (0,1))
                        points=normal['damage'] if outcome==1 else normal['chip']
                        assert int.from_bytes(read('mk_damage',4)[2:],'little')==(points*100+83)//166
                        assert read('mk_psx_fraction',2)[1]==(points*100+83)%166
                    else:
                        assert first_contact is None
                        expected=sum(dx for _,dx in normal['streams'][0])*(-1 if mirror else 1)
                        assert position()-before==expected,(fighter,mirror,kind,'script root motion',position()-before,expected)
                    assert last_age==normal['lengths'][outcome],(fighter,mirror,kind,outcome,'recovery',last_age,normal['lengths'][outcome])
                    cases.append(dict(fighter=fighter,facing=int(mirror),normal=normal['name'],outcome=('miss','hit','block')[outcome],
                        contact=first_contact,recovered=last_age))
            print(f'Source normal timing/damage passed for fighter {fighter}, facing {int(mirror)}',flush=True)
    # A last-active-field hit must still connect and use contact-relative
    # recovery. The following field must miss. Punches retain their fixed
    # five-sleep finish window instead of acquiring a kick-style hit hold.
    for mirror in (False,True):
        for kind,key in ((0,2),(2,512)):
            normal=data['fighters'][0]['normals'][kind]
            for late in (0,1):
                reset(1,mirror)
                write('mk_x',[112,0] if mirror else [0,112])
                pad(0,key)
                for _ in range(16):
                    field()
                    if value('mk_action'):break
                pad(0,0)
                when=normal['active_end']+late
                while value('mk_action_tick')<when:field()
                own=read('mk_x')[0]
                write('mk_x',[own,own-30 if mirror else own+30])
                field()
                assert value('mk_hits',2)==(0 if late else 1),(kind,mirror,late,'active window edge')
                for _ in range(100):
                    if not value('mk_action'):break
                    field()
                expected=normal['lengths'][0] if late or kind<2 else normal['lengths'][1]+when-normal['startup_ticks']
                assert value('mk_action_tick')==expected,(kind,mirror,late,'late contact recovery')
                cases.append(dict(fighter=1,facing=int(mirror),normal=normal['name'],test='last active field' if not late else 'first inactive field'))
    for fighter in (1,2,3,5):
        for mirror in (False,True):
            reset(fighter,mirror)
            # Isolate throw eligibility from emergency body repell while
            # the physical pad close waits in the captured input FIFO.
            write('mk_no_repell',[255])
            write('mk_x',[64,44] if mirror else [44,64])
            pad(0,(64 if mirror else 128)|1)
            for _ in range(16):
                field()
                if value('mk_action'):break
            assert value('mk_action')==10 and value('mk_throw_owner')==1,(fighter,mirror,'close LP did not attempt native throw',{n:list(read(n,4 if n in ('mk_x','mk_prop_y','mk_camera','mk_psx_buttons') else 2)) for n in ('mk_x','mk_camera','mk_action','mk_strike_kind','attack_facing','mk_dispatch_face','mk_unthrowable','mk_reaction','mk_native_jump','mk_prop_y','mk_psx_buttons','mk_button_mode')},scene.limits())
            cases.append(dict(fighter=fighter,facing=int(mirror),test='Forward+LP enters native throw'))
    reset(1)
    write('mk_input_phase',[0]);write('motion_last_age',[0,0])
    for _ in range(120):field()
    assert read('motion_last_age',2)==bytes([110,110]),'input timestamp clock is not 55/60'
    pad(0,256)
    for _ in range(16):
        field()
        if read('previous',2)[1]&8:break
    stamp=value('mk_lk_stamp',2);clock=value('mk_input_clock',2)
    for _ in range(60):field()
    assert (value('mk_input_clock',2)-clock)&65535==55,'native input clock advanced by process fields'
    assert value('mk_lk_stamp',2)==stamp,'holding LK changed its original close timestamp'
    pad(0,0)
    reset(1)
    write('mk_damage',[0,0,99,0])
    pad(1,2048)
    for _ in range(10):field()
    pad(0,2)
    for _ in range(24):
        field()
        if value('mk_hits',2):break
    assert value('mk_hits',2)==1 and read('mk_blocks',4)==bytes(4),'lethal chip did not make Block fail'
    assert int.from_bytes(read('mk_damage',4)[2:],'little')>=100
    cases.append(dict(test='55 Hz input timestamps, Kano charge clock, lethal Block chip'))
    # MKOS visits fighters sequentially. The first successful strike
    # fastxfers the later fighter before its old attack can run.
    for first in (0,1):
        reset(1);write('mk_dispatch_first',[first]);write('mk_no_repell',[255])
        pad(0,512);pad(1,512)
        for _ in range(24):
            field()
            if value('mk_hits',2) or int.from_bytes(read('mk_hits',4)[2:],'little'):break
        hits=[0,0];hits[first]=1
        assert read('mk_hits',4)==b''.join(n.to_bytes(2,'little') for n in hits),'first fighter must interrupt the later simultaneous normal'
        damage=[0,0];damage[1-first]=14;fractions=[83,83];fractions[1-first]=159
        assert read('mk_damage',4)==b''.join(n.to_bytes(2,'little') for n in damage),'ordered normal used inherited damage'
        assert read('mk_psx_fraction',2)==bytes(fractions)
        cases.append(dict(test='native ordered simultaneous high kicks: first contact cancels later attack',first=first))
    return dict(passed=True,cases=cases,full_strength=166)
