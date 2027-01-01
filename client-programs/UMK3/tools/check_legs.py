"""Native Sonya leg-grab command, sleeps, paired roots and release on AVR."""
import json,struct
from pathlib import Path
from native_picture import asset_dir
from native_fixture import Scene
from source_damage_freeze import display_damage


def exercise(api,symbols,reset,edges=False):
    out=asset_dir();scene=Scene(api,symbols);cases=[]
    data=json.loads((out/'legs.json').read_text());owner=data['owner'];omap=data['owner_pose_ids'];vmaps=data['victim_pose_ids']
    def raw(n,c=2):return scene.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0,signed=False):return int.from_bytes(raw(n,4)[p*2:p*2+2],'little',signed=signed)
    def pair(n,p,v):b=list(raw(n));b[p]=v;scene.write(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;scene.write(n,struct.pack('<HH',*b))
    def y(p):return word('mk_prop_y',p,True)*65536+word('mk_jump_fraction',p)
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(p=0,key=0,other=0):
        run('mk_input_ready');keys=[0,0];keys[p]=key;keys[1-p]=other;scene.write('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
    def setup(p,mirror,slot=2,first=None):
        reset(3,mirror);scene.write('mk_round_wins',[0,0]);scene.write('mk_match_done',[0]);t=1-p;f=(1,2,3,5,6,4)[slot]
        for name in ('mk_fighter','mk_roster','oldfighter'):pair(name,t,f)
        scene.write('mk_throw_owner',[0]);scene.write('mk_no_combos',[1]);scene.write('mk_dispatch_first',[p if first is None else first])
        base=scene.camera()>>16;points=[0,0];points[p]=(base+(220 if mirror else 100))*65536+12345;points[t]=points[p]+(-180 if mirror else 180)*65536+42000
        scene.place_roots(points);scene.face_players();words('mk_jump_fraction',p,1111);words('mk_jump_fraction',t,54321)
    def begin(p,other=0):
        old=word('audio_effects');field(p,32|1|2048,other)
        assert val('mk_action',p)==12 and val('mk_strike_kind',p)==14,'Down+LP+Block did not select the native leg grab'
        assert word('audio_effects')==old+1 and val('audio_sfx_last')==45,'leg grab did not play native deep whoosh'
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    if edges:
        if edges!='ko':
            for p in (0,1):
                for extra,accepted in ((0,True),(512,True),(256,True),(1024,True)):
                    setup(p,False);field(p,32|1|2048|extra)
                    assert (val('mk_action',p)==12 and val('mk_strike_kind',p)==14)==accepted,'leg required-button mask incorrectly rejected extra buttons'
                    cases.append(dict(test='required-button predicate permits additional held buttons',player=p,extra=extra))
                for missing in (32,1,2048):
                    setup(p,False);field(p,(32|1|2048)&~missing)
                    assert not (val('mk_action',p)==12 and val('mk_strike_kind',p)==14),'leg accepted without Down/LP/Block'
                    cases.append(dict(test='missing required control refuses leg grab',player=p,missing=missing))
                for previous,scale in ((0,0),(3,0),(5,2)):
                    setup(p,False);t=1-p;begin(p)
                    for _ in range(9):field(p)
                    pair('mk_combo_hits',t,previous);pair('mk_damage_scale',t,scale);pair('mk_unthrowable',t,1)
                    points=[scene.q16(i)+(48<<16) for i in (0,1)];points[t]=((points[p]>>16)+65)*65536+(scene.q16(t)&65535);scene.place_roots(points)
                    field(p);assert val('mk_unthrowable',t)==1 and val('mk_combo_hits',t)==previous+1,'paired takeover lost flags or hit history'
                    target=data['targets'][2]
                    for _ in range(target['release']):field(p)
                    points_native=35 if previous+1<=3 else 8
                    if scale:points_native>>=2
                    assert (word('mk_damage',t),val('mk_psx_fraction',t))==display_damage(1+points_native),'UMK3 leg release protection threshold or existing damage protection'
                    assert val('mk_unthrowable',t)==1,'leg release cleared pre-existing throw protection'
                    cases.append(dict(test='deferred35/8 native damage, protection and captured flags',player=p,previous_hits=previous,damage_protection=scale))
                # A subsequent leg command must use actual getup state and must
                # not be mistaken for the completed owner of the previous pair.
                setup(p,False);t=1-p;begin(p)
                for _ in range(9):field(p)
                points=[scene.q16(i)+(48<<16) for i in (0,1)];points[t]=points[p]+65*65536;scene.place_roots(points);field(p)
                for _ in range(110):
                    if val('mk_throw_victim_tick')==data['targets'][2]['getup']:break
                    field(p)
                else:raise AssertionError('leg victim never reached getup entry')
                field(p,32|1|2048)
                assert not (val('mk_action',p)==12 and val('mk_strike_kind',p)==14),'ACT_LEGGED guard opened before victim getup visit'
                field(p);field(p)
                points=[scene.q16(i)+(48<<16) for i in (0,1)];points[p]=points[t]-180*65536;scene.place_roots(points);scene.face_players()
                field(p,32|1|2048)
                assert val('mk_action',p)==12 and val('mk_strike_kind',p)==14,'completed old owner cancelled a fresh legal leg grab'
                field(p);assert val('mk_action',p)==12 and val('mk_action_tick',p)==2
                cases.append(dict(test='getup predicate opens after actual victim visit; old tracker cannot cancel new move',player=p))
                # Source check_stay_down freezes the last floor image at a KO.
                setup(p,False);t=1-p;begin(p)
                for _ in range(9):field(p)
                d,fraction=display_damage(140);words('mk_damage',t,d);pair('mk_psx_fraction',t,fraction)
                points=[scene.q16(i)+(48<<16) for i in (0,1)];points[t]=points[p]+65*65536;scene.place_roots(points);field(p)
                for _ in range(120):
                    field(p)
                    if val('mk_round_state')==2:break
                else:raise AssertionError('leg KO did not reach winner state')
                last=data['targets'][2]['stream'][data['targets'][2]['getup']-1][0]
                for _ in range(8):
                    assert val('mk_reaction',t)==55 and word('mk_dispatch_pose',t)==vmaps[2][str(last)],'KO victim displayed getup or replayed inherited ending'
                    field(p)
                cases.append(dict(test='leg KO stays down through winner transition',player=p))
        throws=json.loads((out/'throws.json').read_text())['fighters']
        for slot,f in enumerate((1,2,3,5,6,4)):
            for p in (0,1):
                setup(p,False,slot);t=1-p
                for n in ('mk_fighter','mk_roster','oldfighter'):scene.write(n,[f,f])
                points=[scene.q16(i)+(48<<16) for i in (0,1)];points[t]=points[p]+38*65536;scene.place_roots(points);scene.face_players()
                recipe=throws[slot][slot]
                # Seed the exact lethal boundary. Cyrax's native half-protected
                # 26-point slam takes13, so the former16-HP victim survived it.
                amount=recipe['damage']>>(1 if recipe.get('owner_flags',0)&4 else 0)
                d,fraction=display_damage(166-amount);words('mk_damage',t,d);pair('mk_psx_fraction',t,fraction)
                field(p,1);assert val('mk_action',p)==10,'ordinary LP failed to enter a native body throw'
                for _ in range(240):
                    field(p)
                    if val('mk_round_state')==2:break
                else:raise AssertionError(('body-throw KO never reached victory',f,p,{n:list(raw(n,4 if n in ('mk_damage','mk_round_tick') else 2)) for n in ('mk_round_state','mk_round_tick','mk_ending_done','mk_action','mk_reaction','mk_react_age','mk_throw_owner','mk_throw_victim_tick','mk_damage')}))
                last=recipe['stream'][recipe['getup']-1][1];face=last>>15;last&=32767
                for _ in range(8):
                    assert val('mk_reaction',t)==55 and word('mk_dispatch_pose',t)==last and val('mk_dispatch_face',t)==face,'body-throw corpse got up or changed its final orientation'
                    field(p)
                cases.append(dict(test='shared body-throw KO holds native last floor picture and facing through victory',fighter=f,player=p,lethal_native_strength=amount))
        assert raw('__bss_end',16)==bytes([165])*16,'leg edge stack guard overwritten'
        return dict(passed=True,cases=cases)
    for p in (0,1):
        for mirror in (False,True):
            setup(p,mirror);start=scene.q16(p);begin(p);dx=0
            for age,r in enumerate(owner['programs'][0]):
                if age:field(p)
                dx+=r['dx'];assert scene.q16(p)==start+(-dx if mirror else dx)*65536,(age,'instant intro root adjustment')
                assert word('mk_dispatch_pose',p)==omap[str(r['pose'])],(age,'miss picture')
                assert val('mk_action',p)==12 and val('mk_no_block',p)==1
            field(p);assert not val('mk_action',p) and not val('mk_no_block',p),'miss terminal wake did not enter JOY'
            field(p,2);assert val('mk_action',p)==1,'first live ordinary close after leg miss refused'
            cases.append(dict(test='all61 miss fields, instantaneous intro roots, sound and terminal control',player=p,mirror=mirror))
            setup(p,mirror);begin(p,32|2048)
            for _ in range(9):field(p,other=32|2048)
            points=[scene.q16(i)+(48<<16) for i in (0,1)];points[1-p]=points[p]+(-65 if mirror else 65)*65536;scene.place_roots(points)
            field(p,other=32|2048)
            assert word('mk_blocks',1-p)==1 and not val('mk_throw_owner'),'low guard did not choose blocked path'
            for age,r in enumerate(owner['programs'][1]):
                if age:field(p,other=32|2048)
                assert word('mk_dispatch_pose',p)==omap[str(r['pose'])],(age,'blocked hold/retract picture')
            field(p);assert not val('mk_action',p),'blocked leg grab did not return after69 total fields'
            cases.append(dict(test='low guard, native24-field hold, both retract parts and69-field return',player=p,mirror=mirror))
    print('Native leg-grab miss and block timelines passed',flush=True)
    for slot,f in enumerate((1,2,3,5,6,4)):
        for p in (0,1):
            for mirror in (False,True):
                for first in (p,1-p):
                    setup(p,mirror,slot,first);t=1-p;begin(p)
                    for _ in range(9):field(p)
                    points=[scene.q16(i)+(48<<16) for i in (0,1)];points[t]=((points[p]>>16)+(-65 if mirror else 65))*65536+(scene.q16(t)&65535);scene.place_roots(points)
                    fraction=scene.q16(t)&65535;target_fraction=word('mk_jump_fraction',t);face=int(not mirror);expected_x=scene.q16(t);expected_y=target_fraction
                    field(p)
                    assert val('mk_throw_owner')==p+1 and val('mk_action',t)==17,'native leg strike did not take over victim'
                    recipe=data['targets'][slot];release=recipe['release'];previous_age=None;landing_fraction=None
                    for age in range(recipe['victim_end']+3):
                        if age:field(p)
                        if age<owner['owner_end']:
                            assert word('mk_dispatch_pose',p)==omap[str(owner['programs'][2][age]['pose'])],(age,'paired owner picture')
                        if age<release:
                            r=recipe['stream'][age];pose,flip,xoff,yy,flags=r
                            if flags&8:
                                if not flags&64:expected_x=((scene.q16(p)>>16)+(-xoff if face else xoff))*65536+fraction
                                expected_y=yy*65536+target_fraction
                            expected_x=scene.integrate(expected_x,0)
                            assert scene.q16(t)==expected_x,(f,p,mirror,first,age,'held integer X match',scene.q16(t),expected_x)
                            assert y(t)==expected_y,(f,p,mirror,first,age,'shake/offset Y',y(t),expected_y)
                            assert word('mk_dispatch_pose',t)==vmaps[slot][str(pose)],(age,'paired victim picture')
                            assert val('mk_unthrowable',t)==0,'takeover changed a clear M_NOFLIP flag'
                        elif val('mk_action',t)==17:
                            tick=val('mk_throw_victim_tick');released=bool(val('throw_edge')&8)
                            if released:
                                actual_age=tick-1;r=recipe['stream'][actual_age];pose,flip,xoff,yy,flags=r
                                assert previous_age is None or actual_age==previous_age+1 or actual_age==recipe['land'],(age,'released process did not visit independently')
                                if flags&1:
                                    expected_y=yy*65536+recipe['fractions'][actual_age]+target_fraction
                                    assert y(t)==expected_y,(age,actual_age,'released fractional flight')
                                else:
                                    if landing_fraction is None:landing_fraction=word('mk_jump_fraction',t)
                                    assert y(t)==landing_fraction,'land/getup did not preserve the final live fraction'
                                assert word('mk_dispatch_pose',t)==vmaps[slot][str(pose)],(age,actual_age,'flight/floor/getup cursor')
                                assert (word('mk_damage',t),val('mk_psx_fraction',t))==display_damage(36),'leg slam damage was not applied on release'
                                previous_age=actual_age
                        if age>=owner['owner_end']:assert not val('mk_action',p),'leg owner failed to recover on56'
                    assert not val('mk_action',t) and not val('mk_throw_owner'),'leg victim remained locked after getup'
                    assert word('mk_hits',p)==1,'deferred damage was counted as another strike'
                    cases.append(dict(test='paired shake/offsets, independent release, full fractional flight, damage and getup',victim=f,player=p,mirror=mirror,first=first))
        print(f'Native paired leg-grab release passed: victim{f}',flush=True)
    assert raw('__bss_end',16)==bytes([165])*16,'leg-grab stack guard overwritten'
    return dict(passed=True,cases=cases)
