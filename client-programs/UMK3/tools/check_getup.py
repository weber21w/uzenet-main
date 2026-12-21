"""Human MKREACT gup2 / MKJOY direct getup entries on the actual AVR.

Native rules load through real reaction/throw starts. Boundary fixtures seek
only within grounded recovery, preserving source object pictures and fractions.
Up/Down tests use source process order, raw native pictures and two-field tails;
specials must be chosen by MOVES before the recovering fighter's next visit.
"""
import json,struct
from pathlib import Path
from native_fixture import Scene
from source_geometry import strike_geometry
from source_movement import VELOCITY,GRAVITY


def exercise(api,symbols,reset,only=None):
    out=Path(__file__).resolve().parents[1]/'build/actors';scene=Scene(api,symbols)
    fighters=(1,2,3,5);native=json.loads((out/'reactions.json').read_text())['fighters'];ground=json.loads((out/'ground.json').read_text())['fighters'];throws=json.loads((out/'throws.json').read_text())['fighters'];ext=json.loads((out/'extended.json').read_text())['fighters'];cases=[]
    def raw(n,c=2):return scene.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0):return struct.unpack('<HH',raw(n,4))[p]
    def signed(n,p=0):return struct.unpack('<hh',raw(n,4))[p]
    def pair(n,p,v):b=list(raw(n));b[p]=v;scene.write(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;scene.write(n,struct.pack('<HH',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(p=0,key=0,other=0,probe=False):
        run('mk_input_ready');keys=[0,0];keys[p]=key;keys[1-p]=other;scene.write('mk_input_raw',struct.pack('<HH',*keys))
        if probe:
            t=1-p;pair('mk_projectile',t,val('mk_fighter',t)+1);pair('mk_projectile_age',t,10);pair('mk_projectile_flip',t,0)
            words('mk_projectile_x',t,(scene.camera()>>16)+160);words('mk_projectile_y',t,-1000)
        run('mk_simulated')
    def layout(f,p,mirror,first,gap=110):
        reset(f,mirror);base=scene.camera()>>16;points=[0,0];points[p]=(base+(190 if mirror else 80))<<16;points[1-p]=points[p]+((-gap if mirror else gap)<<16)
        points[p]+=59876;points[1-p]+=3541;scene.place_roots(points);scene.face_players();scene.write('mk_no_repell',[255]);scene.write('mk_no_combos',[1]);scene.write('mk_dispatch_first',[first])
    def begin_reaction(f,p,mirror,first,kind=8):
        layout(f,p,mirror,first);slot=fighters.index(f);pair('mk_react_pending',p,kind+1);field(p)
        assert val('mk_reaction',p)==kind+1 and val('mk_react_age',p)==0
        r=native[slot]['reactions'][kind*2];assert r['getup']==native[slot]['reactions'][kind*2+1]['getup']
        fraction=65535 if p^mirror else 0
        # Held records keep the object's picture, so a skipped age needs its image too.
        words('react_pose',p,r['stream'][r['getup']-2][0])
        pair('mk_react_age',p,r['getup']-2);words('mk_prop_y',p,0);pair('mk_launch_height',p,0);words('mk_jump_fraction',p,fraction);field(p)
        assert val('mk_react_age',p)==r['getup']-1 and val('mk_unthrowable',p)
        assert word('mk_dispatch_pose',p)==r['stream'][r['getup']-1][0]
        return slot,r,fraction
    def seek_reaction(p,r,age):
        if age>=r['getup']:
            field(p);assert val('mk_react_age',p)==r['getup'] and not val('mk_unthrowable',p)
            if age>r['getup']:words('react_pose',p,r['stream'][age-1][0]);pair('mk_react_age',p,age-1);field(p)
        assert val('mk_react_age',p)==age and word('mk_dispatch_pose',p)==r['stream'][age][0]
    def begin_throw(f,p,mirror,first):
        slot=fighters.index(f);owner_slot=(slot+1)%4;owner=1-p;layout(f,p,mirror,first,gap=40)
        fs=[f,f];fs[owner]=fighters[owner_slot];scene.write('mk_fighter',fs);scene.write('mk_roster',fs)
        field(p,other=1);assert val('mk_throw_owner')==owner+1 and val('mk_action',p)==17
        r=throws[owner_slot][slot];pair('mk_throw_tick',0,r['release']);field(p)
        if not val('throw_edge')&8:field(p)
        assert val('throw_edge')&8,'native throw release did not run'
        fraction=65535 if p^mirror else 0;words('mk_jump_fraction',p,fraction)
        return slot,r,fraction
    def seek_throw(p,r,next_age):
        # The owner is one visit ahead when the victim is dispatched first.
        offset=int(val('mk_dispatch_first')==p)
        scene.write('mk_throw_victim_tick',[next_age-1]);scene.write('mk_throw_tick',[min(next_age-1+offset,r['owner_end'])]);words('mk_prop_y',p,0);pair('mk_launch_height',p,0);field(p)
        assert val('mk_throw_victim_tick')==next_age and val('mk_action',p)==17
        assert word('mk_dispatch_pose',p)==r['stream'][next_age-1][1]&32767
    def jump_check(p,fraction,picture):
        assert val('mk_native_jump',p) and val('mk_movement_step',p)==1,'getup Up acquired a stance-entry delay'
        assert word('native_jump_saved',p)==picture,'jump retained previous rather than next_anirate getup picture'
        assert struct.unpack('<bb',raw('mk_native_y'))[p]==(fraction+VELOCITY+GRAVITY)//65536,'getup jump lost native Y fraction'
        assert word('mk_jump_fraction',p)==fraction and not val('mk_unthrowable',p) and not val('mk_no_block',p)
    def duck_check(slot,p,fraction,entry):
        g=ground[slot]['states']['1'];expected=g['poses'][-1 if entry else 0]&32767
        assert val('mk_stance',p)==1 and not val('mk_native_jump',p)
        assert val('mk_button_mode',p)==(2 if entry else 0),'wrong getup duck button vector'
        assert word('mk_dispatch_pose',p)==expected,'wrong immediate getup duck picture'
        assert word('mk_jump_fraction',p)==fraction and not val('mk_unthrowable',p) and not val('mk_no_block',p)
        return expected
    def history(f,p,mirror,move='cast'):
        h=0x23 if f==1 else 0x11 if f==5 else 0x21
        key=2 if f in (1,5) else 1
        if move=='low':key=1
        if move=='rush':
            if f==1:
                words('mk_lk_stamp',p,(word('mk_input_clock')-82)&65535);words('previous',p,2048);return 0
            h=0x11;key=512
        if mirror:h^=(h&0x11)<<1
        words('motion_history',p,h);pair('motion_age',p,20);pair('motion_total',p,2);pair('motion_last_age',p,0)
        return key
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    if only in (None,'reactions'):
        for f in fighters:
            for p in (0,1):
                for mirror in (False,True):
                    first=p if mirror else 1-p
                    for kind in (4,8):
                        for mode in ('entry-down','entry-up','late-down','late-up','tail-up','tail-down'):
                            slot,r,fraction=begin_reaction(f,p,mirror,first,kind);entry=mode.startswith('entry');tail=mode.startswith('tail');key=32 if mode.endswith('down') else 16
                            age=r['getup']-1 if entry else r['length']-3 if tail else r['getup']+3
                            seek_reaction(p,r,age);prior=r['stream'][age][0]
                            field(p,key|(2048 if mode=='entry-down' else 0),probe=True)
                            if tail:
                                assert val('mk_reaction',p)==kind+1 and val('mk_react_age',p)==r['length']-2 and not val('mk_stance',p) and not val('mk_native_jump',p),'terminal getup sleep accepted a direction'
                                field(p,key);assert val('mk_reaction',p)==kind+1 and val('mk_react_age',p)==r['length']-1
                                field(p,key);assert not val('mk_reaction',p)
                                if key==16:
                                    assert not val('mk_native_jump',p),'natural getup return skipped JOY_ENTRY sleep'
                                    field(p,key);assert val('mk_native_jump',p) and word('native_jump_saved',p)==r['stream'][-1][0]
                                else:assert val('mk_stance',p)==1,'held Down did not enter duck on natural return'
                            elif key==32 and entry:
                                assert not val('mk_reaction',p);current=duck_check(slot,p,fraction,True)
                                assert val('mk_movement_done',p)==2,'last-duck entry did not begin its first loop sleep'
                                assert word('mk_collision_frame',p)==(current if first==p else prior)
                                field(p,32|2048);assert val('mk_stance',p)==3,'raw Block after last-duck entry missed its first wake'
                            elif kind==4:
                                assert val('mk_reaction',p)==5 and not val('mk_native_jump',p) and not val('mk_stance',p),'sweep getup incorrectly accepted late Down or Up'
                            elif key==32:
                                assert not val('mk_reaction',p);current=duck_check(slot,p,fraction,False)
                                assert word('mk_collision_frame',p)==(current if first==p else prior)
                            else:
                                assert not val('mk_reaction',p);current=r['stream'][age+1][0];jump_check(p,fraction,current)
                                assert word('mk_collision_frame',p)==(current if first==p else prior)
                            cases.append(dict(test='native reaction getup direction/pose/vector/terminal boundaries',fighter=f,player=p,mirror=mirror,kind=kind,input=mode))
            for p in (0,1):
                for mirror in (False,True):
                    for key in (16,32):
                        slot,r,fraction=begin_reaction(f,p,mirror,p);seek_reaction(p,r,r['getup']+3)
                        scene.write('mk_round_state',[1]);scene.write('mk_round_tick',[0,0]);field(p,key)
                        assert not val('mk_native_jump',p) and not val('mk_stance',p),'direct getup controls bypassed the closed round control gate'
                        cases.append(dict(test='getup direction inputs remain disabled during round results',fighter=f,player=p,mirror=mirror,key=key))
            print(f'Native reaction getup controls passed for fighter {f}',flush=True)
    if only in (None,'throws'):
        for f in fighters:
            for p in (0,1):
                for mirror in (False,True):
                    for first in (0,1):
                        for mode in ('entry-down','entry-up','late-down','late-up','tail-up','tail-down'):
                            slot,r,fraction=begin_throw(f,p,mirror,first);entry=mode.startswith('entry');tail=mode.startswith('tail');key=32 if mode.endswith('down') else 16
                            age=r['getup'] if entry else r['victim_end']-2 if tail else r['getup']+4;seek_throw(p,r,age);prior=r['stream'][age-1][1]&32767
                            field(p,key|(2048 if mode=='entry-down' else 0),probe=True)
                            if tail:
                                assert val('mk_action',p)==17 and not val('mk_native_jump',p) and val('mk_throw_victim_tick')==r['victim_end']-1,'terminal thrown getup accepted a direction'
                                field(p,key);assert val('mk_action',p)==17 and val('mk_throw_victim_tick')==r['victim_end']
                                field(p,key);assert val('mk_action',p)==0
                                if key==16:
                                    assert not val('mk_native_jump',p),'thrown natural return skipped stance sleep'
                                    if val('mk_stance',p)==8:
                                        turns=ground[slot]['states']['8']['length']
                                        for _ in range(turns):field(p,key)
                                        assert val('mk_stance',p)==0 and not val('mk_native_jump',p),'return turn skipped its stance-entry sleep'
                                    field(p,key);assert val('mk_native_jump',p)
                                    # The native turn, when needed, becomes the retained jump entry picture.
                                    expected=ground[slot]['states']['8']['poses'][-1]&32767 if (r['stream'][r['getup']][1]>>15)==0 else r['stream'][r['victim_end']-1][1]&32767
                                    assert word('native_jump_saved',p)==expected
                                else:assert val('mk_stance',p)==1
                            elif key==32:
                                assert val('mk_action',p)==0;current=duck_check(slot,p,fraction,entry)
                                assert word('mk_collision_frame',p)==(current if first==p else prior)
                                if entry:
                                    before_face=val('attack_facing',p)
                                    expected_face=int(not mirror)^bool(r['stream'][age][1]&32768)
                                    assert before_face==expected_face,'last-duck entry changed original thrown object facing'
                                    field(p,32|2048)
                                    if expected_face!=int(mirror):
                                        assert val('mk_stance',p)==9,'duck loop failed to turn before checking held Block'
                                        for _ in range(ground[slot]['states']['9']['length']):field(p,32|2048)
                                        assert val('mk_stance',p)==1
                                        field(p,32|2048)
                                    assert val('mk_stance',p)==3,'thrown getup duck entry missed native raw Block wake'
                            else:
                                assert val('mk_action',p)==0;current=r['stream'][age][1]&32767;jump_check(p,fraction,current)
                                assert word('mk_collision_frame',p)==(current if first==p else prior)
                            if r['owner_end']>age+2 and not tail:assert val('mk_action',1-p)==10,'victim getup ended independent owner recovery'
                            cases.append(dict(test='native thrown getup direction/pose/vector/terminal boundaries',fighter=f,player=p,mirror=mirror,first=first,input=mode))
            print(f'Native thrown getup controls passed for fighter {f}',flush=True)
    if only in (None,'commands'):
        for f in fighters:
            for p in (0,1):
                for mirror in (False,True):
                    first=1-p
                    for move in ('cast','low','rush'):
                        if move=='low' and f!=5 or move=='rush' and f not in (1,5):continue
                        for phase in ('closed','entry','last-before-tail','tail'):
                            slot,r,fraction=begin_reaction(f,p,mirror,first)
                            age=r['getup']-1 if phase=='closed' else r['getup'] if phase=='entry' else r['length']-3 if phase=='last-before-tail' else r['length']-2
                            seek_reaction(p,r,age);prior=r['stream'][age][0];key=history(f,p,mirror,move);field(p,key)
                            if phase=='closed':assert val('mk_reaction',p)==9 and val('mk_react_age',p)==r['getup'],'special became legal before getup back_to_normal'
                            else:
                                expected=12 if move=='rush' else 11
                                assert val('mk_action',p)==expected and not val('mk_reaction',p),(f,p,mirror,move,phase,'getup special did not fastxfer')
                                if move=='rush':assert word('prop_saved',p)==prior and word('mk_dispatch_pose',p)==prior,'special ran after next getup animation wake'
                                if move=='low':assert val('mk_strike_kind',p)==12
                            cases.append(dict(test='pre-visit reaction-getup special legality and old object picture',fighter=f,player=p,mirror=mirror,move=move,phase=phase))
                    for opened in (False,True):
                        slot,r,fraction=begin_throw(f,p,mirror,first);seek_throw(p,r,r['getup']+int(opened));key=history(f,p,mirror);field(p,key)
                        assert val('mk_action',p)==(11 if opened else 17),(f,p,mirror,opened,'thrown getup special gate')
                        if opened:
                            field(p);field(p);again=history(f,p,mirror,'rush' if f in (1,5) else 'cast');field(p,again)
                            assert val('mk_action',p)==11 and val('mk_special_choice',p)==0,'detached thrown-getup tracker unlocked a subsequent special action'
                        cases.append(dict(test='thrown getup clears reacting gate after its own entry visit',fighter=f,player=p,mirror=mirror,opened=opened))
            print(f'Native getup special boundaries passed for fighter {f}',flush=True)
        # An earlier opponent process can supersede an accepted switch xfer.
        for p in (0,1):
            for mirror in (False,True):
                for first in (0,1):
                    for attack in ('throw','projectile'):
                        f=5;slot,r,fraction=begin_reaction(f,p,mirror,first);seek_reaction(p,r,r['getup']+3)
                        if attack=='throw':
                            points=[scene.q16(i)+(48<<16) for i in (0,1)];points[1-p]=points[p]+((-40 if mirror else 40)<<16);scene.place_roots(points);scene.face_players()
                        else:
                            shooter=1-p;geom=ext[slot]['strikes'][5];a,b,top,w,h,*_=strike_geometry(geom['box'],geom['flags'],0,0);face=int(not mirror)
                            bounds=native[slot]['bounds'][r['stream'][r['getup']+3][0]];words('mk_projectile_x',shooter,(scene.q16(p)>>16)+48-(b if face else a)-w//2)
                            words('mk_projectile_y',shooter,-native[slot]['ground']+(bounds[1]+bounds[3])//2-top-h//2)
                            pair('mk_projectile',shooter,6);pair('mk_projectile_age',shooter,10);pair('mk_projectile_flip',shooter,face)
                        key=history(f,p,mirror,'rush');field(p,key,1 if attack=='throw' else 0)
                        assert val('mk_special_choice',p)==12,'switch lookup did not select before actor visits'
                        if first!=p:
                            assert val('mk_action',p)!=12,'earlier opponent takeover failed to supersede accepted special'
                            if attack=='throw':assert val('mk_action',p)==17
                            else:assert val('mk_reaction',p)!=0
                        else:
                            assert val('mk_action',p)==12 and not val('mk_throw_owner'),'native special setup did not precede later throw/hit check'
                            if attack=='projectile':assert val('mk_react_pending',p),'late projectile did not queue victim next wake'
                        cases.append(dict(test='earlier opponent fastxfer supersedes accepted special; later one defers',player=p,mirror=mirror,first=first,attack=attack))
    assert raw('__bss_end',16)==bytes([165])*16,'native getup stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
