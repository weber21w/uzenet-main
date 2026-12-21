"""Native M_NOBLOCK/M_NOFLIP and is_he_airborn rules on the linked AVR.

MKUTIL is_he_blocking/back_to_normal, MKJOY toss_check, MOVES init_special,
MKREACT reaction_start_chores/r_freeze and MKSTAT allow_moves are the oracle.
"""
import json,struct
from pathlib import Path
from native_fixture import Scene
from source_geometry import strike_geometry


def exercise(api,symbols,reset):
    out=Path(__file__).resolve().parents[1]/'build/actors';scene=Scene(api,symbols);cases=[]
    ext=json.loads((out/'extended.json').read_text())['fighters']
    reactions=json.loads((out/'reactions.json').read_text())['fighters']
    def raw(n,c=2):return scene.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0):return struct.unpack('<HH',raw(n,4))[p]
    def pair(n,p,v):b=list(raw(n));b[p]=v;scene.write(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;scene.write(n,struct.pack('<HH',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(keys=(0,0)):
        run('mk_input_ready');scene.write('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
    def setup(f=1,mirror=False,gap=100,first=0):
        reset(f,mirror);base=scene.camera()>>16;scene.place_roots([(base+(180 if mirror else 180-gap))<<16,(base+(180-gap if mirror else 180))<<16]);scene.face_players();scene.write('mk_no_repell',[255]);scene.write('mk_dispatch_first',[first]);scene.write('mk_no_combos',[1])
    def shot(slot,target=0,mirror=False):
        p=1-target;rule=ext[slot]['strikes'][5];a,b,top,w,h,*_=strike_geometry(rule['box'],rule['flags'],0,0)
        flip=int(not mirror) if target==0 else int(mirror)
        pair('mk_projectile',p,(1,2,3,5)[slot]+1);pair('mk_projectile_age',p,10);pair('mk_projectile_flip',p,flip)
        words('mk_projectile_x',p,(scene.q16(target)>>16)+48-(b if flip else a)-w//2)
        words('mk_projectile_y',p,-reactions[slot]['ground']+47)
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for slot,f in enumerate((1,2,3,5)):
        print(f'Checking native protections for fighter {f}',flush=True)
        for mirror in (False,True):
            for name,key,gap,no_block,kind in [('HP',2,100,0,0),('LP',1,100,0,1),('HK',512,100,1,2),('LK',256,100,1,3),('elbow',2,40,1,8),('knee',512,40,1,9)]:
                setup(f,mirror,gap);shot(slot,mirror=mirror);field((key|2048,0))
                assert val('mk_strike_kind')==kind,(f,mirror,name,'wrong normal fixture')
                assert val('mk_no_block')==no_block and not val('mk_unthrowable'),(f,mirror,name,'init protection')
                assert word('mk_blocks')==1-no_block and word('mk_hits',1)==no_block,(f,mirror,name,'raw block during attack',word('mk_blocks'),word('mk_hits',1),list(raw('mk_action')))
                assert not val('mk_projectile',1),'projectile missed protection probe'
                field((2048,0))
                if f==2 and no_block:assert not val('mk_unthrowable') and val('mk_no_block'), 'freeze must clear M_NOFLIP and set M_NOBLOCK'
                else:assert val('mk_unthrowable') and not val('mk_no_block'),'normal hit/block chores must set M_NOFLIP and clear M_NOBLOCK'
                cases.append(dict(test='raw block and independent throw flag during real attack/reaction',fighter=f,mirror=mirror,normal=name,blocked=not no_block))
            # Source SMOVE queues: specials use init_special, even grounded casts.
            setup(f,mirror);history=0x23 if f==1 else 0x11 if f==5 else 0x21
            # Left-facing commands use their absolute-direction counterpart.
            if mirror:history=0x21 if f==1 else 0x33 if f==5 else 0x23
            scene.write('motion_history',struct.pack('<HH',history,0));scene.write('motion_age',[20,0]);scene.write('motion_total',[2,0]);scene.write('motion_last_age',[0,0])
            field((2 if f in (1,5) else 1,0))
            assert val('mk_action')==11,(f,mirror,'native projectile command did not start',val('mk_action'))
            assert val('mk_no_block') and not val('mk_unthrowable')
            shot(slot,mirror=mirror);field((2048,0))
            assert word('mk_hits',1)==1 and not word('mk_blocks'),(f,mirror,'cast incorrectly blocked')
            cases.append(dict(test='grounded special sets no-block but remains throwable before hit',fighter=f,mirror=mirror))
    for slot,f in enumerate((1,2,3,5)):
        for mirror in (False,True):
            setup(f,mirror);scene.write('mk_react_pending',[5,0]);field()
            assert val('mk_unthrowable') and not val('mk_no_block'),'sweep reaction chores'
            rule=reactions[slot]['reactions'][8]
            for _ in range(100):
                if val('mk_react_age')>=rule['getup']:break
                assert val('mk_unthrowable'),'throw protection cleared before getup'
                field()
            else:raise AssertionError('native getup not reached')
            assert val('mk_reaction')==5 and not val('mk_unthrowable') and not val('mk_no_block'),'getup must back_to_normal before animation ends'
            cases.append(dict(test='native reaction protects against throws until exact getup entry',fighter=f,mirror=mirror,age=val('mk_react_age')))
            setup(f,mirror);scene.write('mk_react_pending',[33,0]);field()
            assert val('mk_unthrowable') and not val('mk_no_block')
            shot(slot,mirror=mirror);field((2048,0))
            assert word('mk_blocks')==1 and not word('mk_hits',1),'grounded hit reaction incorrectly rejects raw block'
            cases.append(dict(test='grounded normal hit reaction can raw-block despite reaction action',fighter=f,mirror=mirror))
    for mirror in (False,True):
        for name,action,y,protect,allowed in [('idle',0,0,0,True),('standing punch startup',1,0,0,True),('kick startup',2,0,0,True),('frozen',14,0,0,True),('native Y minus one',14,-1,0,False),('native Y plus one',14,1,0,False),('reaction protection',14,0,1,False)]:
            setup(1,mirror,40);pair('mk_action',1,action);pair('mk_stun',1,250);words('mk_prop_y',1,y);pair('mk_unthrowable',1,protect);pair('mk_no_block',1,int(action in (2,14)));pair('mk_button_mode',1,0)
            field((1,0));assert bool(val('mk_throw_owner'))==allowed,(mirror,name,'native toss eligibility',val('mk_throw_owner'))
            cases.append(dict(test='toss uses native Y, facing and M_NOFLIP rather than action category',mirror=mirror,state=name,allowed=allowed))
        setup(1,mirror,40);saved=struct.unpack('<HH',raw('native_walk_saved',4));scene.write('native_walk_saved',struct.pack('<HH',saved[0]^0x8000,saved[1]));pair('mk_idle_age',0,0);field((1,0))
        assert not val('mk_throw_owner'),'toss accepted owner facing away'
        cases.append(dict(test='toss requires actual cached bitmap facing',mirror=mirror))
        # A flight object can still be at integer ground before its first
        # physics or on its final descending field. The landing process stops
        # velocity and allow_moves clears ACT_LAND for human players.
        for age,first,allowed in [(0,0,False),(40,0,False),(40,1,True),(41,0,True)]:
            setup(1,mirror,40,first);pair('mk_native_jump',1,1);pair('mk_jump_fields',1,40);pair('mk_movement_step',1,age);pair('mk_button_mode',1,0);field((1,0))
            assert bool(val('mk_throw_owner'))==allowed,(mirror,age,first,'flight velocity / landing order',val('mk_throw_owner'),val('mk_movement_step',1))
            cases.append(dict(test='ground integer with active vertical velocity is airborne until own landing visit',mirror=mirror,age=age,first=first,allowed=allowed))
        for age,first,close in [(0,0,False),(40,0,False),(40,1,True),(41,0,True)]:
            for key,normal,replacement in [(2,0,8),(512,2,9)]:
                setup(1,mirror,40,first);pair('mk_native_jump',1,1);pair('mk_jump_fields',1,40);pair('mk_movement_step',1,age);pair('mk_button_mode',1,0);field((key,0))
                assert val('mk_strike_kind')==(replacement if close else normal),(mirror,age,first,'native elbow/knee airborne predicate',val('mk_strike_kind'))
                cases.append(dict(test='close elbow/knee uses native vertical velocity and landing visit order',mirror=mirror,age=age,first=first,button=key,close=close))
        for age,blocked in [(0,False),(40,True),(41,True)]:
            setup(1,mirror);pair('mk_native_jump',0,1);pair('mk_jump_fields',0,40);pair('mk_movement_step',0,age);pair('mk_button_mode',0,0);shot(0,mirror=mirror);field((2048,0))
            assert bool(word('mk_blocks'))==blocked and bool(word('mk_hits',1))!=blocked,(mirror,age,'block vertical-velocity eligibility',word('mk_blocks'),word('mk_hits',1))
            cases.append(dict(test='raw block rejects first jump field and permits stopped human landing',mirror=mirror,age=age,blocked=blocked))
    # These commands assign upward velocity while still at integer ground.
    # Run the special owner first, then its opponent's LP before physics.
    for f,key,history in [(3,2,0x13),(5,512,0x11)]:
        for mirror in (False,True):
            setup(f,mirror,40,1)
            # The target faces left when P0 faces right.
            absolute=history if mirror else history^((history&0x11)<<1)
            scene.write('motion_history',struct.pack('<HH',0,absolute));scene.write('motion_age',[0,20]);scene.write('motion_total',[0,2]);scene.write('motion_last_age',[0,0])
            field((1,key))
            assert val('mk_action',1)==12 and not val('mk_throw_owner'),(f,mirror,'ground-level special startup lost native upward velocity')
            assert not val('mk_unthrowable',1),'special fixture accidentally protected by M_NOFLIP'
            cases.append(dict(test='real square/flying startup is airborne before first physics despite integer ground',fighter=f,mirror=mirror))
    assert raw('__bss_end',16)==bytes([165])*16,'protection checks damaged stack guard'
    return dict(passed=True,cases=cases)
