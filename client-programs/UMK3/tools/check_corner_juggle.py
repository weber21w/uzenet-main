"""Execute corner, juggle and cancel rules in the linked AVR game.

The constants/branches are from MKREPELL, MKREACT, MKCOMBO and MOVES.
Input snapshots are injected before simulation, so assertions name video fields.
"""
import json,struct,os
from pathlib import Path
from native_picture import asset_dir
OUT=asset_dir()
FIGHTERS=(1,2,3,5)


def exercise(api,symbols,reset):
    cases=[];desired=[0,0]
    reactions=json.loads((OUT/'reactions.json').read_text())
    throws=json.loads((OUT/'throws.json').read_text())
    guard=symbols['__bss_end']&4095
    api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    if os.environ.get('UMK3_STACK_WATCH'):
        api.command(f'WATCH SET 0 SRAM W {guard} {guard+15}')
        if 'mk_empty_read' in symbols:api.command(f'BREAK SET {symbols["mk_empty_read"]//2}')
    from native_fixture import Scene
    scene=Scene(api,symbols)
    def read(n,count=2):return scene.read(n,count)
    def val(n,p=0):return read(n)[p]
    def word(n,p=0):return struct.unpack('<HH',read(n,4))[p]
    def signed(n,p=0):return struct.unpack('<hh',read(n,4))[p]
    def write(n,v):scene.write(n,v)
    def pair(n,p,v):a=list(read(n));a[p]=v;write(n,a)
    def run(n):
        api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
        if os.environ.get('UMK3_STACK_WATCH'):
            state=api.command('READ_REGS');hit=api.command('WATCH HIT')
            assert not hit.get('hit') and state['pc']!=symbols.get('mk_empty_read',-2)//2,('guard/empty read',hit,state,api.command('CALLSTACK 16'))
    def field():
        run('mk_input_ready');write('mk_input_raw',struct.pack('<HH',*desired));run('mk_simulated')
    def until(fn,label,limit=160):
        for _ in range(limit):
            field()
            if fn():return
        raise AssertionError((label,{n:list(read(n)) for n in ('mk_action','mk_action_tick','mk_reaction','mk_react_age','mk_x','mk_combo_phase')}))
    def position(p):return scene.q16(p)
    def prepare(f=1,mirror=False):
        desired[:]=[0,0];reset(f,mirror);write('mk_camera',[48]);write('mk_x',[40,70] if not mirror else [70,40]);write('previous',[0]*4)
    def corner_entry():
        assert val('mk_reaction')==0 and val('mk_react_pending')==178,'corner callback must wait for already visited attacker'
        field();assert val('mk_reaction')==50 and val('mk_react_age')==0 and not val('mk_react_pending')
    # Raw 3-pixel emergency repell, fractional continuity and half-speed pushing.
    for mirror in (False,True):
        prepare(mirror=mirror);write('mk_x',[40,60] if not mirror else [60,40]);write('position_fraction',[3,3]);write('mk_motion_remainder',struct.pack('<HH',8111,8111))
        before=[position(0),position(1)];field();sign=-1 if not mirror else 1
        assert [position(0)-before[0],position(1)-before[1]]==[sign*0x30000,-sign*0x30000]
        assert word('mk_motion_remainder')==8111 and val('position_fraction')&7==3
        cases.append(dict(test='native emergency repell retains all fractions',mirror=mirror))
        prepare(mirror=mirror);write('mk_x',[40,65] if not mirror else [65,40]);desired[0]=64 if mirror else 128
        before=[position(0),position(1)];field()
        # Both fighters must move equally at half of P1's native velocity.
        delta=[position(0)-before[0],position(1)-before[1]]
        assert delta[0]==delta[1] and 0<abs(delta[0])<0x30000,delta
        cases.append(dict(test='51-pixel body contact pushes both at half speed',mirror=mirror,delta_native=delta[0]))
    for mirror in (False,True):
        prepare(mirror=mirror);write('mk_x',[40,65] if not mirror else [65,40]);before=[position(0),position(1)]
        desired[:]=[64,128] if mirror else [128,64];field()
        assert [position(0),position(1)]==before,'opposed inward velocities must both stop'
        cases.append(dict(test='opposed body pushes stop both players',mirror=mirror))
    prepare();write('mk_x',[40,60]);write('mk_no_repell',[2]);before=[position(0),position(1)]
    field();assert [position(0),position(1)]==before and val('mk_no_repell')==1
    field();assert position(0)-before[0]==-0x30000 and position(1)-before[1]==0x30000
    cases.append(dict(test='no-repell uses native post-decrement counter'))
    prepare();write('mk_x',[40,60]);write('mk_action',[0,14]);write('mk_stun',[0,250]);write('mk_launch_height',[0,100]);before=[position(0),position(1)]
    field();assert [position(0),position(1)]==before,'vertically separated native bounds must permit crossover'
    cases.append(dict(test='native vertical hurt-bound grace permits crossover'))
    # Corner callbacks use original hit/block counters, not total round hits.
    for mirror in (False,True):
        for corner,blocked in ((False,False),(True,False),(True,True)):
            prepare(mirror=mirror)
            if corner:scene.corner(mirror)
            write('mk_react_blocks',[0,2 if blocked else 5]);desired[1]=2048 if blocked else 0;desired[0]=2
            until(lambda:val('mk_react_pending')==178 or val('mk_reaction')==50 if corner else val('mk_reaction',1)!=0,'punch corner callback')
            if corner and not blocked:assert not val('mk_reaction',1) and not val('mk_react_blocks',1),'ccp3 must immediately exit victim into block loop'
            if corner and blocked:assert val('mk_reaction',1)==32 and val('mk_react_blocks',1)==3,'blocked punch uses cc_punch fastxfer and retains its shake'
            desired[:]=[0,0]
            if corner:
                corner_entry()
                assert val('mk_reaction')==50 and val('mk_no_block')==0,('attacker Ken transfer preserves ordinary punch protection',mirror,blocked,list(read('mk_reaction')))
                recipe=reactions['fighters'][0]['reactions'][98]
                before=position(0);age=val('mk_react_age')
                field();expected=recipe['motion'][age+1][0]*(1 if mirror else -1)
                assert position(0)-before==expected,('Ken velocity',position(0)-before,expected)
                until(lambda:val('mk_reaction')==0,'Ken recovery',80)
                assert not val('mk_no_block')
            else:assert val('mk_reaction',1)==51,'midstage repeated punch must stumble instead of corner transfer'
            cases.append(dict(test='native repeated-punch corner/stumble callback',mirror=mirror,corner=corner,blocked=blocked))
    for mirror in (False,True):
        for low,away in ((True,False),(True,True),(False,True)):
            prepare(mirror=mirror);scene.corner(mirror)
            threshold=(5 if low else 6)-(2 if away else 0);write('mk_react_blocks',[0,threshold-1]);desired[0]=1 if low else 2
            until(lambda:val('mk_action_tick')==9,'corner punch startup',16)
            desired[1]=(64 if mirror else 128) if away else 0;field();desired[:]=[0,0]
            corner_entry()
            assert val('mk_reaction')==50 and val('mk_react_blocks',1)==0,(mirror,low,away,'punch hold/away threshold')
            cases.append(dict(test='native HP/LP hold-away escape thresholds',mirror=mirror,low_punch=low,away=away,threshold=threshold))
    prepare();scene.corner(False);scene.duck(field,desired=desired);desired[0]=34
    until(lambda:val('mk_reaction',1)==9,'corner uppercut escape');desired[:]=[0,0]
    corner_entry()
    assert val('mk_reaction')==50
    for _ in range(17):field()
    assert val('mk_reaction')==50 and signed('mk_prop_y',1)<-68,'Ken transfer ended before the launched victim returned'
    until(lambda:val('mk_reaction')==0,'Ken waits for native opponent height')
    assert signed('mk_prop_y',1)>=-68
    cases.append(dict(test='corner Ken escape waits for opponent below 68 native pixels'))
    # Airborne recovery remains hittable, including a one-native-pixel lift that
    # renders at zero scaled elevation. Follow-up origin must not round to ground.
    for f in FIGHTERS:
        for height in (-1,-20):
            prepare(f);write('mk_x',[40,70]);write('mk_action',[0,17]);write('mk_prop_y',struct.pack('<hh',0,height));write('mk_jump_fraction',struct.pack('<HH',0,60001));write('mk_launch_height',[0,0 if height==-1 else 13])
            desired[0]=2
            until(lambda:val('mk_action')!=0,'juggle punch startup',12)
            # Keep a synthetic released victim alive until this punch's active field.
            for _ in range(20):
                pair('mk_action',1,17);write('mk_prop_y',struct.pack('<hh',0,height));field()
                if val('mk_reaction',1):break
            assert val('mk_reaction',1),'synthetic released victim did not accept contact'
            assert val('mk_reaction',1)==11,(f,height,'native air punch branch',val('mk_reaction',1))
            origin=struct.unpack('<ii',read('react_origin',8))[1]
            assert origin==height*65536+60001,(f,height,origin,'unquantized juggle origin')
            assert val('mk_combo_hits',1)==1
            cases.append(dict(test='thrown victim hittable with exact fractional juggle origin',fighter=f,height=height))
    for mirror in (False,True):
        for clearance in (90,91):
            prepare(mirror=mirror);scene.wall_clearance(mirror,clearance)
            desired[0]=1;field();desired[0]=0
            assert bool(val('mk_throw_owner'))==(clearance>=91),(mirror,clearance,'native wall clearance')
            cases.append(dict(test='throw wall clearance keeps fractional native X',mirror=mirror,clearance=clearance))
    # A released throw is independent of the owner, and a hit must detach the
    # victim so old flight/landing scripts cannot overwrite the new reaction.
    prepare(3);write('mk_x',[40,64]);desired[0]=1
    until(lambda:val('mk_throw_owner')==1,'throw start',20);desired[0]=0
    rule=throws['fighters'][2][2]
    until(lambda:val('mk_throw_tick')>=rule['release']+2,'throw release')
    pair('mk_action',0,3);field()
    assert val('mk_throw_owner')==1 and val('mk_action',1)==17,'owner interruption erased released throw'
    pair('mk_action',0,0);pair('mk_action_tick',0,0);pair('mk_hit_latched',0,0);pair('mk_button_mode',0,1)
    # Preserve actual thrown Y/fraction; position the owner for a fast standing kick.
    # Place the released pair away from either actual stage wall; keep the
    # victim's real airborne pose, Y and fraction. The thrower's independent
    # controller is free to attack after the simulated incoming interruption.
    write('mk_camera',[48]);write('mk_x',[40,70]);desired[0]=512
    until(lambda:val('mk_action')==2,'released throw juggle kick startup',12)
    # The throw travels toward P1; hold a valid striking separation while
    # testing whether the contact detaches the victim controller.
    for _ in range(12):
        write('mk_camera',[48]);write('mk_x',[40,60]);field()
        if val('mk_reaction',1):break
    assert val('mk_reaction',1),('released throw victim was not hittable',{n:list(read(n,4 if n in ('mk_hits','mk_damage','mk_prop_y') else 2)) for n in ('mk_action','mk_action_tick','mk_strike_kind','mk_hit_latched','mk_hits','mk_damage','mk_prop_y','attack_facing','mk_throw_tick','throw_edge')},list(struct.unpack('<8h',read('mk_hurt_box',16))),list(struct.unpack('<8h',read('mk_attack_box',16))))
    desired[0]=0
    elapsed=val('mk_react_elapsed',1);field();assert val('mk_react_elapsed',1)==elapsed+1
    assert val('mk_action',1)!=17
    cases.append(dict(test='released throw survives owner interruption and detaches on juggle'))
    # Blocking during an ordinary grounded hit is allowed; combo/elbow reactions
    # set M_NOBLOCK. Seed a live normal frame to isolate the native contact rule.
    for no_block in (False,True):
        prepare();write('mk_x',[40,70]);desired[0]=2
        until(lambda:val('mk_reaction',1)!=0,'first grounded punch');desired[0]=0
        pair('mk_no_block',1,int(no_block));pair('mk_hit_latched',0,0);pair('mk_action_tick',0,9);desired[1]=2048
        old=word('mk_blocks',1);field()
        assert word('mk_blocks',1)-old==int(not no_block),(no_block,'reaction block gate')
        cases.append(dict(test='grounded reaction block gate honors native no-block flag',no_block=no_block))
    # CPU combo decisions use the same native profile as reaction odds.
    # After four sleeps, native diff>=2 takes the graph without pad input.
    cpu_rules=json.loads((OUT/'cpu-rules.json').read_text())
    # The optimized portrait frontend has no difficulty selector. Its
    # unchanged Normal(1) initializer may be folded away by LTO; a debugger
    # cannot inject Easy/Hard into code which does not contain those paths.
    difficulties=(0,1,2) if 'mk_difficulty' in symbols else (1,)
    for f in FIGHTERS:
        for difficulty in difficulties:
            prepare(f,True);write('mk_x',[64,40]);desired[1]=2
            until(lambda:val('mk_action',1)==19,'P2 elbow graph entry',20);desired[1]=0
            write('mk_game_mode',[0])
            if 'mk_difficulty' in symbols:write('mk_difficulty',[difficulty])
            root=val('mk_combo_node',1)
            for age in (1,2,3):
                assert val('mk_action_tick',1)==age and val('mk_combo_phase',1)==1
                field()
            assert val('mk_action_tick',1)==4;field()
            native=cpu_rules['port_levels'][min(difficulty,2)]
            if native>=cpu_rules['combo_min_native_difficulty']:assert val('mk_combo_phase',1)==2 and val('mk_combo_node',1)==root and val('mk_action_tick',1)==1
            else:assert val('mk_action',1)==1 and val('mk_combo_phase',1)==4
            cases.append(dict(test='native CPU four-field combo choice',fighter=f,difficulty=difficulty,native_difficulty=native))
    for cpu in (False,True):
        prepare(1);write('mk_x',[0,112]);write('mk_game_mode',[0 if cpu else 1]);write('mk_action',[0,14]);write('mk_stun',[0,250]);scene.duck(field,desired=desired);desired[0]=288
        until(lambda:val('mk_action')!=0,'duck low kick recovery fixture',16)
        assert val('mk_strike_kind')==7
        until(lambda:val('mk_action')==0,'duck low kick recovery')
        duration=val('mk_action_tick')
        expected=json.loads((OUT/'combat.json').read_text())['fighters'][0]['normals'][7]['lengths'][0]+(4 if cpu else 0)
        assert duration==expected,(cpu,duration,expected,'native CPU-opponent recovery')
        cases.append(dict(test='duck low kick human/CPU recovery hold',cpu_opponent=cpu,fields=duration))
    prepare(2);write('mk_x',[40,70]);scene.duck(field,desired=desired);desired[0]=34
    until(lambda:val('mk_reaction',1)==9,'getup special fixture');desired[0]=0
    until(lambda:val('mk_react_age',1)>=128,'native landing',160)
    # Each fighter has its own getup index after landing animation/shake.
    rule=reactions['fighters'][1]['reactions'][16]
    until(lambda:val('mk_react_age',1)>=rule['getup'],'gup2 back_to_normal',60)
    write('mk_x',[0,112])
    for key in (32,0,64,0,1):desired[1]=key;field()
    assert val('mk_action',1)==11 and not val('mk_reaction',1),'native getup did not allow special transfer'
    cases.append(dict(test='gup2 clears reaction flags and permits a fresh special'))
    # A special command cannot cancel a grounded normal's PM_SPECIAL recovery.
    # The existing landing suite separately checks allow_moves interruption.
    prepare(2);write('mk_x',[0,112]);desired[0]=512
    until(lambda:val('mk_action')==2,'HK cancel fixture');desired[0]=32;field();desired[0]=128;field();desired[0]=1;field()
    assert val('mk_action')==2 and not val('mk_projectile'),'special incorrectly cancelled normal recovery'
    cases.append(dict(test='special command cannot cancel native normal recovery'))
    assert api.memory('SRAM',guard,16)==bytes([165])*16,'corner/juggle stack guard overwritten'
    print(f'Native corner/juggle/cancel checks passed: {len(cases)} cases',flush=True)
    return dict(passed=True,cases=cases,stack_guard_bytes=16,cpu_difficulties_tested=list(difficulties),
        cpu_difficulty_control='debugger-adjustable' if 'mk_difficulty' in symbols else 'fixed Normal; Easy/Hard paths are not present in this optimized ROM')
