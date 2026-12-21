"""MKREACT block_exit / ccp3 return into MKJOY block loops on the AVR.

The oracle checks object picture, both horizontal velocities, protections,
ordinary/special gates and the explicit sleep before the loop's first scan.
"""
import json,struct
from pathlib import Path
from native_fixture import Scene


def exercise(api,symbols,reset):
    out=Path(__file__).resolve().parents[1]/'build/actors';scene=Scene(api,symbols);cases=[];fighters=(1,2,3,5)
    native=json.loads((out/'reactions.json').read_text())['fighters'];ground=json.loads((out/'ground.json').read_text())['fighters']
    def raw(n,c=2):return scene.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0):return struct.unpack('<HH',raw(n,4))[p]
    def pair(n,p,v):b=list(raw(n));b[p]=v;scene.write(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;scene.write(n,struct.pack('<HH',*b))
    def vector(n,p=0):return struct.unpack('<ii',raw(n,8))[p]
    def velocity(n,p,v):b=list(struct.unpack('<ii',raw(n,8)));b[p]=v;scene.write(n,struct.pack('<ii',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(p=0,key=0,other=0,camera=False):
        run('mk_input_ready');keys=[0,0];keys[p]=key;keys[1-p]=other;scene.write('mk_input_raw',struct.pack('<HH',*keys));run('mk_camera_ready' if camera else 'mk_simulated')
    def setup(f,p,mirror):
        reset(f,mirror);base=scene.camera()>>16;points=[0,0];points[p]=(base+(210 if mirror else 100))*65536+10001;points[1-p]=points[p]+(-100 if mirror else 100)*65536
        scene.place_roots(points);scene.face_players();scene.write('mk_no_repell',[255]);scene.write('mk_no_combos',[1])
    def command(f,p,mirror):
        h=0x23 if f==1 else 0x11 if f==5 else 0x21
        if mirror:h^=(h&0x11)<<1
        words('motion_history',p,h);pair('motion_age',p,20);pair('motion_total',p,2);pair('motion_last_age',p,0)
        return 2 if f in (1,5) else 1
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for f in fighters:
        for p in (0,1):
            for mirror in (False,True):
                for button in (2,1,512,256):
                    setup(f,p,mirror);t=1-p;r=scene.limits();scene.set_camera(r['left' if mirror else 'right']<<16);wall=r['player_left' if mirror else 'player_right'];points=[0,0];points[t]=(wall<<16)+10001;points[p]=points[t]+(60 if mirror else -60)*65536;scene.place_roots(points);scene.face_players();scene.write('mk_dispatch_first',[p]);pair('mk_react_blocks',t,5)
                    field(p,2)
                    for _ in range(12):
                        if val('mk_action_tick',p)==9:break
                        field(p)
                    else:raise AssertionError('punch did not reach native first collision field')
                    pose=word('mk_dispatch_pose',t);field(p,other=button)
                    assert word('mk_hits',p)==1 and not val('mk_action',t) and not val('mk_reaction',t) and val('mk_stance',t)==2,'new hit/terminal callback must supersede old ordinary close before victim visit'
                    assert word('mk_dispatch_pose',t)==pose,'ccp3 first block-loop sleep must retain pre-hit picture'
                    cases.append(dict(test='new ccp3 reaction cancels earlier ordinary switch close',fighter=f,player=p,mirror=mirror,button=button))
    print('Native terminal-callback ordinary priority passed: 64 cases',flush=True)
    for slot,f in enumerate(fighters):
        for p in (0,1):
            for mirror in (False,True):
                for short in (False,True):
                    for kind in (14,15,17,48):
                        setup(f,p,mirror);state=3 if short else 2;held=2048|(32 if short else 0)
                        pair('mk_stance',p,state);pair('mk_movement_step',p,ground[slot]['states'][str(state)]['length']);pair('mk_movement_done',p,2);pair('mk_button_mode',p,0);field(p,held)
                        pair('mk_react_pending',p,kind+1);field(p,held);r=native[slot]['reactions'][kind*2+int(short)]
                        assert val('mk_reaction',p)==kind+1
                        pair('mk_react_age',p,r['length']-2);field(p,held);pose=word('mk_dispatch_pose',p);face=val('attack_facing',p)
                        expected_short=3+native[slot]['ground']-native[slot]['bounds'][pose][1]<87
                        held=2048|(32 if expected_short else 0)
                        request=(-1 if mirror else 1)*0x12345;actual=-request
                        velocity('mk_command_velocity',p,request);velocity('mk_object_velocity',p,actual)
                        pair('mk_combo_hits',p,3);pair('mk_react_blocks',p,4);pair('mk_damage_scale',p,2);pair('mk_unthrowable',p,1);pair('mk_no_block',p,1)
                        field(p,held,camera=True)
                        assert not val('mk_reaction',p) and val('mk_stance',p)==(3 if expected_short else 2),'block_exit must enter its native block loop instead of JOY_ENTRY'
                        assert vector('mk_command_velocity',p)==0 and vector('mk_object_velocity',p)==0,'block_shake terminal stop_me must clear both velocities before block_exit'
                        assert word('mk_dispatch_pose',p)==pose and val('attack_facing',p)==face,'block_exit changed picture or facing'
                        assert not any(val(n,p) for n in ['mk_combo_hits','mk_react_blocks','mk_damage_scale','mk_unthrowable','mk_no_block','mk_button_mode']),'back_to_normal flags/ordinary button vector'
                        run('mk_simulated')
                        # A later external setter during the sleeping block
                        # loop must survive until a real native stop.
                        velocity('mk_command_velocity',p,request);velocity('mk_object_velocity',p,actual)
                        for _ in range(2):
                            field(p,held);assert word('mk_dispatch_pose',p)==pose and vector('mk_command_velocity',p)==request,'held native block loop must retain image/request'
                        field(p,held|2);assert not val('mk_action',p) and val('mk_stance',p)==(3 if expected_short else 2),'block return enabled ordinary HP'
                        key=32 if expected_short else 0;field(p,key);unblock=7 if expected_short else 6;g=ground[slot]['states'][str(unblock)]
                        assert val('mk_stance',p)==unblock and word('mk_dispatch_pose',p)==(g['poses'][0]&32767),'first released-block wake must start native unblock immediately'
                        assert vector('mk_command_velocity',p)==request
                        for _ in range(g['length']):field(p,key)
                        if expected_short:
                            assert val('mk_stance',p)==1 and vector('mk_command_velocity',p)==request,'duck-unblock must return directly to duck loop without stop_me'
                            field(p);rise=ground[slot]['states']['5']
                            for _ in range(rise['length']):field(p)
                        assert vector('mk_command_velocity',p)==0 and vector('mk_object_velocity',p)==0,'unblock reaction_exit did not stop at its terminal wake'
                        cases.append(dict(test='block_shake stops then block_exit retains picture and loop setters through native unblock',fighter=f,player=p,mirror=mirror,short=short,kind=kind))
                # Specials are enabled by back_to_normal even though the
                # ordinary block-loop vector remains disabled.
                setup(f,p,mirror);pair('mk_react_pending',p,16);field(p,2048);r=native[slot]['reactions'][30]
                pair('mk_react_age',p,r['length']-1);field(p,2048);field(p,command(f,p,mirror))
                assert val('mk_action',p)==11 and not val('mk_reaction',p),'block-loop return incorrectly retained PM_REACTING'
                cases.append(dict(test='block_exit opens special gate before ordinary block vector',fighter=f,player=p,mirror=mirror))
        print(f'Native block-loop exit checks passed: {f}',flush=True)
    # ccp3 is terminal: it takes over the attacker and immediately block_exit,
    # without running the victim's sampled punch-hit/block shake program.
    for f in fighters:
        for p in (0,1):
            for mirror in (False,True):
                for low in (False,True):
                    setup(f,p,mirror);t=1-p;r=scene.limits();scene.set_camera(r['left' if mirror else 'right']<<16);wall=r['player_left' if mirror else 'player_right'];points=[0,0];points[t]=(wall<<16)+10001;points[p]=points[t]+(60 if mirror else -60)*65536;scene.place_roots(points);scene.face_players();scene.write('mk_dispatch_first',[p]);pair('mk_react_blocks',t,4 if low else 5)
                    pair('mk_react_pending',t,4 if low else 3);before=word('mk_dispatch_pose',t);field(p)
                    assert not val('mk_reaction',t) and not val('mk_react_blocks',t) and not val('mk_combo_hits',t),'ccp3 must terminate into block_exit immediately'
                    assert word('mk_dispatch_pose',t)==before and val('mk_stance',t)==2,'ccp3 block_exit must retain pre-hit picture through first loop sleep'
                    assert val('mk_react_pending',p)==178 and val('react_edge',p)&8,'takeover must queue reacting-locked Ken'
                    cases.append(dict(test='ccp3 immediate block exit retains object and clears counters',fighter=f,player=p,mirror=mirror,low=low))
    # Accepted square/flying-kick setup can run before the victim's ccp3.
    # stop_him must suppress that same field's queued movement/gravity.
    for f in (3,5):
        for p in (0,1):
            for mirror in (False,True):
                setup(f,p,mirror);t=1-p;r=scene.limits();scene.set_camera(r['left' if mirror else 'right']<<16);wall=r['player_left' if mirror else 'player_right'];points=[0,0];points[t]=(wall<<16)+10001;points[p]=points[t]+(60 if mirror else -60)*65536;scene.place_roots(points);scene.face_players();scene.write('mk_dispatch_first',[p]);pair('mk_react_blocks',t,5);pair('mk_react_pending',t,3)
                h=0x13 if f==3 else 0x11
                if mirror:h^=(h&0x11)<<1
                words('motion_history',p,h);pair('motion_age',p,20);pair('motion_total',p,2);pair('motion_last_age',p,0)
                field(p,2 if f==3 else 512,camera=True);y=struct.unpack('<hh',raw('mk_prop_y',4))[p]
                assert vector('mk_command_velocity',p)==0 and vector('mk_object_velocity',p)==0,'takeover_him did not immediately stop both horizontal velocities'
                assert val('mk_react_pending',p)==(142 if y else 178),'Ken must classify the stopped object, before global gravity'
                run('mk_simulated');assert struct.unpack('<hh',raw('mk_prop_y',4))[p]==y,'takeover_him did not stop queued flight gravity on the same field'
                cases.append(dict(test='ccp3 takeover stops already-started special before global physics',fighter=f,player=p,mirror=mirror))
    assert raw('__bss_end',16)==bytes([165])*16,'block exit stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
