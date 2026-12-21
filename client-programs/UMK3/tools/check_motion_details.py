"""MKJOY walking release and action-specific jump facing on the actual AVR.

Expected images come from the native animation lists. WALKWAKE executes
next_anirate before its original direction mask opens. do_flip retains the
object face; angle_jump_land faces once, while jump_up_land never faces.
"""
import json,struct
from pathlib import Path
from native_fixture import Scene


def exercise(api,symbols,reset):
    out=Path(__file__).resolve().parents[1]/'build/actors';scene=Scene(api,symbols)
    native=json.loads((out/'reactions.json').read_text())['fighters'];actions=json.loads((out/'actions.json').read_text())['fighters'];cases=[]
    def raw(n,c=2):return scene.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0):return struct.unpack('<HH',raw(n,4))[p]
    def pair(n,p,v):b=list(raw(n));b[p]=v;scene.write(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;scene.write(n,struct.pack('<HH',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(p=0,key=0,probe=False):
        run('mk_input_ready');keys=[0,0];keys[p]=key;scene.write('mk_input_raw',struct.pack('<HH',*keys))
        if probe:
            t=1-p;pair('mk_projectile',t,val('mk_fighter',t)+1);pair('mk_projectile_age',t,10);pair('mk_projectile_flip',t,0)
            words('mk_projectile_x',t,(scene.camera()>>16)+160);words('mk_projectile_y',t,-1000)
        run('mk_simulated')
    def setup(f,p,mirror,first):
        reset(f,mirror);base=scene.camera()>>16;points=[0,0];points[p]=(base+(235 if mirror else 85))*65536+53147;points[1-p]=points[p]+((-180 if mirror else 180)<<16)
        scene.place_roots(points);scene.face_players();scene.write('mk_dispatch_first',[first]);scene.write('mk_no_repell',[255]);scene.write('mk_no_combos',[1])
        pair('mk_action',1-p,14);pair('mk_stun',1-p,250);words('mk_prop_y',1-p,-180)
        return 64 if mirror else 128
    def other_at(p,delta):
        points=[scene.q16(i)+(48<<16) for i in (0,1)];points[1-p]=points[p]+delta;scene.place_roots(points)
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for slot,f in enumerate((1,2,3,5)):
        for p in (0,1):
            for mirror in (False,True):
                for forward in (False,True):
                    frames=native[slot]['animations'][1 if forward else 2];cycle=len(frames)*5
                    for wakes in (0,5,cycle):
                        toward=setup(f,p,mirror,p if forward else 1-p);key=toward if forward else toward^192
                        field(p,key)
                        assert val('oldmotion',p)==(2 if forward else 1) and val('mk_walk_tick',p)==0
                        for _ in range(wakes):field(p,key)
                        previous=word('mk_dispatch_pose',p);before=scene.q16(p);field(p,0,True)
                        expected=frames[(wakes//5)%len(frames)]
                        assert scene.q16(p)==before and not val('mk_running',p),'walking release did not stop_me'
                        assert word('native_walk_saved',p)&32767==expected and word('mk_dispatch_pose',p)==expected,(f,p,mirror,forward,wakes,'release must advance image before stop/JOY_ENTRY',word('mk_dispatch_pose',p),expected)
                        assert word('mk_collision_frame',p)==(expected if forward else previous),'walk release picture ignored fighter visit order'
                        assert val('mk_movement_done',p)==3 and val('oldmotion',p)==0,'walk release lost the native stance-entry sleep'
                        cases.append(dict(test='walking next_anirate precedes release/return',fighter=f,player=p,mirror=mirror,forward=forward,wakes=wakes))
        print(f'Native walking release pictures passed: {f}',flush=True)
    for slot,f in enumerate((1,2,3,5)):
        for p in (0,1):
            for mirror in (False,True):
                for angle in (False,True):
                    for delta in (-1,0,1):
                        toward=setup(f,p,mirror,1-p);key=16|(toward if angle else 0);field(p,key)
                        if angle:field(p,key)
                        assert val('mk_native_jump',p) and val('mk_movement_step',p)==1
                        original=val('attack_facing',p);end=val('mk_jump_fields',p);pair('mk_movement_step',p,end-1);field(p)
                        assert val('mk_movement_step',p)==end
                        other_at(p,delta);field(p,0,True)
                        expected=int(delta<=0) if angle else original
                        image=native[slot]['animations'][26 if angle else 22][0 if angle else 1]
                        assert val('attack_facing',p)==expected and word('mk_dispatch_pose',p)==image,(f,p,mirror,angle,delta,'landing face/picture',val('attack_facing',p),expected)
                        assert val('mk_dispatch_face',p)==expected and val('mk_movement_step',p)==end+1
                        # Cross again after entry: neither landing process refaces.
                        other_at(p,1 if expected else -1)
                        for _ in range(2):
                            field(p);assert val('mk_native_jump',p) and val('attack_facing',p)==expected,'landing refaced after its entry'
                        cases.append(dict(test='upright retains face; angle faces once at full-position landing',fighter=f,player=p,mirror=mirror,angle=angle,delta=delta))
                for running in (False,True):
                    toward=setup(f,p,mirror,p);field(p,toward|(1024 if running else 0));original=val('attack_facing',p)
                    other_at(p,100*65536 if mirror else -100*65536);field(p,16|toward)
                    assert val('mk_native_jump',p) and val('attack_facing',p)==original,'angle_scan/do_flip unexpectedly faced opponent'
                    cases.append(dict(test='walk/Run angle_scan precedes crossover turn',fighter=f,player=p,mirror=mirror,running=running))
        print(f'Native base jump facing passed: {f}',flush=True)
    # Real air contact loads the native landing rule before seeking its tail.
    for slot,f in enumerate((1,2,3,5)):
        for mirror in (False,True):
            p=slot&1;t=1-p
            for kind in (0,2):
                setup(f,p,mirror,p);pair('mk_action',t,0);words('mk_prop_y',t,0)
                points=[scene.q16(i)+(48<<16) for i in (0,1)];points[t]=points[p]+((-50 if mirror else 50)<<16);scene.place_roots(points)
                pair('mk_action',p,8);pair('mk_action_tick',p,7);pair('mk_stance',p,4);pair('mk_launch_height',p,16);pair('jump_dx',p,(-24 if mirror else 24)&255 if kind else 0)
                field(p);assert val('mk_skill_step',p)==1 and val('mk_hit_latched',p),'air landing rule not loaded by actual contact'
                program=actions[slot]['programs'][actions[slot]['air'][kind]];original=val('attack_facing',p);delta=-1 if not mirror else 1;other_at(p,delta)
                pair('mk_action_tick',p,program['landing']-bool(program['flags']&1));field(p)
                expected=int(delta<=0) if kind else original
                assert val('mk_native_jump',p) and not val('mk_action',p) and val('attack_facing',p)==expected,(f,p,mirror,kind,'controlled landing forced wrong face')
                other_at(p,1 if expected else -1);field(p)
                assert val('attack_facing',p)==expected,'controlled landing refaced on next wake'
                cases.append(dict(test='air contact transfers to action-specific landing face',fighter=f,player=p,mirror=mirror,kind=kind))
    for slot,f in enumerate((1,2,3,5)):
        for p in (0,1):
            for mirror in (False,True):
                toward=setup(f,p,mirror,1-p);pair('mk_react_pending',p,9);field(p)
                r=native[slot]['reactions'][16];pair('mk_react_age',p,r['getup']-1);words('mk_prop_y',p,0);words('mk_jump_fraction',p,0);pair('mk_launch_height',p,0)
                delta=1 if mirror else -1;other_at(p,delta);field(p,16|toward)
                assert val('mk_native_jump',p) and val('attack_facing',p)==int(delta<=0),'direct getup JOY_UP must face before angle_scan'
                assert word('native_jump_saved',p)==r['stream'][r['getup']][0],'direct diagonal getup lost the newly advanced picture'
                cases.append(dict(test='direct getup JOY_UP faces before diagonal selection',fighter=f,player=p,mirror=mirror))
    assert raw('__bss_end',16)==bytes([165])*16,'motion details stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
