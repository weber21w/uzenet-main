"""Native air/special contacts and freeze paths on the compiled AVR ROM.

Inject active actions to isolate collision/reaction behavior; check_specials
separately exercises actual controller command recognition and projectile art.
"""
import json,struct
from pathlib import Path
from source_geometry import strike_geometry,world_hurt,intersects
OUT=Path(__file__).resolve().parents[1]/'build/actors'


def exercise(api,symbols,reset):
    source=json.loads((OUT/'extended.json').read_text())
    poses=json.loads((OUT/'reactions.json').read_text())
    shots=json.loads((OUT/'specials.json').read_text())['projectiles']
    cases=[]
    from native_fixture import Scene
    scene=Scene(api,symbols)
    def read(n,count=1):return scene.read(n,count)
    def val(n,p=0):return read(n,2)[p]
    def word(n,p=0):return int.from_bytes(read(n,4)[p*2:p*2+2],'little')
    def signed(n,count):return struct.unpack('<'+'h'*count,read(n,count*2))
    def write(n,v):scene.write(n,v)
    def field():
        api.command('STEP_INTO');api.command(f'RUN_TO {symbols["mk_simulated"]//2}');api.wait()
    def position():return scene.q16(1)
    def contact(fighter,mirror,kind,blocked=False,air=0,miss=False,lethal=False):
        if fighter==3 and kind==4 and not blocked and not miss and not air:air=40
        reset(fighter,mirror)
        write('mk_camera',[48]);write('mk_x',[72,47] if mirror else [40,65])
        if miss:write('mk_x',[90,20] if mirror else [20,90])
        write('attack_facing',[int(mirror),int(not mirror)])
        if blocked:
            api.command('SET_INPUT 1 2048 1000')
            for _ in range(8):
                field()
                if val('mk_stance',1)==2:break
            assert val('mk_stance',1)==2,'guard input was not sampled'
        if lethal:write('mk_damage',[0,0,99,0])
        if air:write('mk_launch_height',[0,air])
        if kind<4:
            write('mk_action',[8+(kind&1),0]);write('mk_action_tick',[7,0])
            write('mk_stance',[4,0]);write('jump_dx',[(-24 if mirror else 24) if kind>=2 else 0,0])
            # Jump physics stays inherited; start from its first legal step.
            # The launch-height fixture independently selects elevation.
            write('mk_launch_height',[16,air])
        elif kind==4:
            # Initialize the native program from a far starting distance, then
            # place its active pose for an independent geometry test.
            write('mk_x',[112,0] if mirror else [0,112])
            write('mk_action',[12,0]);write('mk_action_tick',[0,0]);field()
            write('mk_camera',[48]);write('mk_x',([90,20] if mirror else [20,90]) if miss else ([72,47] if mirror else [40,65]))
            write('position_fraction',[0,0]);write('mk_launch_height',[0,air])
            write('mk_action_tick',[8 if fighter==5 else 10,0])
        else:
            shot=next(q for q in shots if q['engine_slot']==fighter)
            rule=source['fighters'][(1,2,3,5).index(fighter)]['strikes'][5]
            l0,l1,_,w,*_=strike_geometry(rule['box'],rule['flags'],0,0)
            target=(scene.q16(1)>>16)+48
            x=target-(l1 if mirror else l0)-w//2
            if miss:x+=120 if mirror else -120
            write('mk_projectile',[fighter+1,0]);write('mk_projectile_age',[10,0])
            write('mk_projectile_flip',[int(mirror),0]);write('mk_projectile_x',struct.pack('<hh',x,0))
            slot=(1,2,3,5).index(fighter);y=-poses['fighters'][slot]['ground']+shot['initial_offset'][1]+shot['first_advance_offset'][1]
            write('mk_projectile_y',struct.pack('<hh',y,0));write('shot_fraction',[0]*4)
        write('mk_no_repell',[255]) # Independently check trajectories, not body repell.
        field()
    for slot,fighter in enumerate((1,2,3,5)):
        native=poses['fighters'][slot]
        for kind,rule in enumerate(source['fighters'][slot]['strikes']):
            for mirror in (False,True):
                for blocked in (False,True):
                    contact(fighter,mirror,kind,blocked)
                    frame=word('mk_collision_frame',1)
                    root=signed('mk_collision_root',4)[2:]
                    hurt=world_hurt(native['bounds'][frame],root,not mirror,rule['flags']&1)
                    assert signed('mk_hurt_box',8)[4:]==hurt
                    l0,l1,top,w,h,*_=strike_geometry(rule['box'],rule['flags'],0,0)
                    x,y=signed('mk_attack_root',4)[:2]
                    left=x+(l1 if mirror else l0)
                    attack=(left,y+top,left+w,y+top+h)
                    assert signed('mk_attack_box',8)[:4]==attack
                    if fighter==3 and kind==4 and blocked:
                        assert not intersects(attack,hurt) and not word('mk_hits') and not word('mk_blocks',1),'square wave hit a grounded guard'
                        cases.append(dict(fighter=fighter,strike=rule['name'],facing=int(mirror),grounded_guard_whiff=True))
                        continue
                    assert intersects(attack,hurt),(fighter,kind,mirror,blocked,'fixture missed',attack,hurt)
                    assert word('mk_blocks',1)==int(blocked),(fighter,kind,mirror,blocked,'blocks',word('mk_blocks',1),list(read('mk_action',2)),word('mk_psx_buttons',1))
                    assert word('mk_hits')==int(not blocked),(fighter,kind,mirror,blocked,'hits',word('mk_hits'))
                    points=max(1,rule['chip'] if blocked else rule['damage'])
                    assert word('mk_damage',1)==(points*100+83)//166,(fighter,kind,blocked,'damage')
                    assert val('mk_psx_fraction',1)==(points*100+83)%166
                    if not blocked and rule['port_reaction']==255:
                        assert val('mk_action',1)==14 and val('mk_stun',1)==source['freeze_ticks']
                    else:
                        expected=14+rule['block_reaction'] if blocked else rule['port_reaction']
                        assert val('mk_reaction',1)==expected+1,(fighter,kind,blocked,'reaction',val('mk_reaction',1),expected)
                        short=-hurt[1]<87
                        recipe=native['reactions'][expected*2+int(short)]
                        origin=position();expected_position=origin;oldage=0;impact_height=struct.unpack('<ii',read('react_origin',8))[1]
                        sweep=0
                        if expected==17:
                            x=struct.unpack('<4h',read('mk_collision_root',8))[2];r=scene.limits()
                            if (r['right']+319-x if val('attack_facing',1) else x-r['left'])>=83:sweep=0x30000*(-1 if mirror else 1)
                        # Isolate victim motion from the still-moving attacker.
                        write('mk_action',[0,val('mk_action',1)])
                        write('mk_stance',[0,val('mk_stance',1)])
                        write('mk_jump_height',[0,val('mk_jump_height',1)])
                        write('mk_launch_height',[0,val('mk_launch_height',1)])
                        # A cancelled rebound keeps its velocity, which would slide the
                        # attacker out to the native maximum-distance stop.
                        for name in ('mk_command_velocity','mk_object_velocity'):write(name,[0]*4)
                        api.command('CLEAR_INPUT 1')
                        for _ in range(220):
                            camera=val('mk_camera');stopped=val('react_edge',1)&1
                            field();age=val('mk_react_age',1)
                            if not val('mk_reaction',1):break
                            if age>oldage:
                                desired=expected_position+(0 if stopped else recipe['motion'][age][0]*(-1 if mirror else 1))+sweep
                                expected_position=scene.integrate(expected_position,desired-expected_position)
                                assert position()==expected_position,(fighter,kind,blocked,age,'native 16.16 motion',position(),expected_position)
                            oldage=age
                        else:raise AssertionError((fighter,kind,'reaction locked'))
                        duration=recipe['length']
                        if recipe['landing']:
                            touchdown=next(i+1 for i,e in enumerate(recipe['stream'][:recipe['landing']]) if recipe['motion'][i][1]+impact_height>=0)
                            duration=touchdown+recipe['length']-recipe['landing']
                        assert val('mk_react_elapsed',1)==duration,(fighter,kind,blocked,'duration',val('mk_react_elapsed',1),duration)
                        # Long flights can encounter the reused arena edge.
                        actual=position()-origin
                        assert position()==expected_position,(fighter,kind,mirror,blocked,'final native push',position(),expected_position)
                        assert not val('mk_guard_stun',1) and not val('mk_launch_height',1)
                    cases.append(dict(fighter=fighter,strike=rule['name'],facing=int(mirror),blocked=blocked))
                contact(fighter,mirror,kind,miss=True)
                assert not word('mk_hits') and not word('mk_blocks',1),(fighter,kind,mirror,'far strike connected')
                assert not intersects(signed('mk_attack_box',8)[:4],signed('mk_hurt_box',8)[4:])
                cases.append(dict(fighter=fighter,strike=rule['name'],facing=int(mirror),miss=True))
        print(f'Native air/special boxes, damage and reactions passed for fighter {fighter}',flush=True)
    for slot,fighter in enumerate((1,2,3,5)):
        for mirror in (False,True):
            for kind in (0,3,4,5):
                rule=source['fighters'][slot]['strikes'][kind]
                contact(fighter,mirror,kind,air=40)
                overlap=intersects(signed('mk_attack_box',8)[:4],signed('mk_hurt_box',8)[4:])
                assert bool(word('mk_hits'))==overlap
                if overlap:
                    reaction=rule['port_reaction']
                    if reaction in (9,32,37):reaction=13
                    if reaction==255:assert val('mk_action',1)==14 and val('mk_launch_height',1)==40
                    else:
                        assert val('mk_reaction',1)==reaction+1,(fighter,kind,mirror,'air reaction')
                        assert struct.unpack('<ii',read('react_origin',8))[1]==-60*65536,'native launch lost its impact elevation'
                cases.append(dict(fighter=fighter,strike=rule['name'],facing=int(mirror),victim_height=40,hit=overlap))
        if fighter!=2:
            contact(fighter,False,5,blocked=True,lethal=True)
            assert word('mk_blocks',1)==0 and word('mk_hits')==1 and word('mk_damage',1)>=100,'lethal projectile chip stayed blocked'
            cases.append(dict(fighter=fighter,move='lethal projectile chip breaks guard'))
    print('Airborne victim branches and lethal special chip passed',flush=True)
    for mirror in (False,True):
        for air in (0,40):
            contact(2,mirror,5,air=air)
            assert val('mk_action',1)==14
            height=val('mk_launch_height',1);pose=word('frozen_pose',1)
            assert height==air
            assert pose==word('mk_collision_frame',1),'freeze did not retain the contact pose'
            for tick in range(1,source['freeze_ticks']):
                field()
                assert val('mk_action',1)==14 and val('mk_stun',1)==source['freeze_ticks']-tick
                assert val('mk_launch_height',1)==height and word('frozen_pose',1)==pose
            field()
            assert val('mk_action',1)!=14
            if air:
                assert val('mk_reaction',1)==40,'air thaw did not enter falling/getup path'
                for _ in range(100):
                    field()
                    if not val('mk_reaction',1):break
                assert not val('mk_launch_height',1) and not val('mk_reaction',1)
            cases.append(dict(move='freeze exact hold, retained pose and thaw',facing=int(mirror),height=air,fields=source['freeze_ticks']))
        contact(2,mirror,5)
        # A second ice contact wakes the victim and freezes the caster.
        shot=next(q for q in shots if q['engine_slot']==2)
        rule=source['fighters'][1]['strikes'][5]
        l0,l1,_,w,*_=strike_geometry(rule['box'],rule['flags'],0,0)
        x=(scene.q16(1)>>16)+48-(l1 if mirror else l0)-w//2
        write('mk_projectile',[3,0]);write('mk_projectile_age',[10,0]);write('mk_projectile_flip',[int(mirror),0])
        write('mk_projectile_x',struct.pack('<hh',x,0));write('mk_projectile_y',struct.pack('<hh',-poses['fighters'][1]['ground']+47,0))
        # Player 1's process runs first. The hit wakes the victim this field;
        # takeover_him only schedules the caster, which freezes on its next visit.
        write('mk_dispatch_first',[0]);field()
        assert val('mk_action',1)!=14 and val('mk_action')!=14,'second ice hit did not wake the victim first'
        field();assert val('mk_action')==14 and val('mk_action',1)!=14,'double freeze did not backfire'
        cases.append(dict(move='double-freeze backfire',facing=int(mirror)))
    print('Exact freeze hold, airborne thaw and double-freeze backfire passed',flush=True)
    return dict(passed=True,cases=cases)
