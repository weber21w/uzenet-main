"""MKGAME requested p*_xvel versus MKOBJ actual oxvel on the real AVR.

set_x_vel writes requested velocity only. MKREPELL starts each field from
those requests and writes object velocities; gravity_n_bounds clamps only
objects. stop_me clears both. Explicit values below follow those original
operations, rather than deriving expectations from runtime movement records.
"""
import struct,json
from pathlib import Path
from native_fixture import Scene


def exercise(api,symbols,reset):
    scene=Scene(api,symbols);cases=[];fighters=(1,2,3,5)
    reactions=json.loads((Path(__file__).resolve().parents[1]/'build/actors/reactions.json').read_text())['fighters']
    def raw(n,c=2):return scene.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0):return struct.unpack('<HH',raw(n,4))[p]
    def pair(n,p,v):b=list(raw(n));b[p]=v;scene.write(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;scene.write(n,struct.pack('<HH',*b))
    def vector(n):return list(struct.unpack('<ii',raw(n,8)))
    def velocity(n,p,v):b=vector(n);b[p]=v;scene.write(n,struct.pack('<ii',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(p=0,key=0,other=0,camera=False):
        run('mk_input_ready');keys=[0,0];keys[p]=key;keys[1-p]=other;scene.write('mk_input_raw',struct.pack('<HH',*keys))
        run('mk_camera_ready' if camera else 'mk_simulated')
    def setup(f,p,mirror,gap=160,no_repell=255):
        reset(f,mirror);base=scene.camera()>>16;points=[0,0];points[p]=(base+(220 if mirror else 100))*65536+10001;points[1-p]=points[p]+((-gap if mirror else gap)<<16)
        scene.place_roots(points);scene.face_players();scene.write('mk_no_repell',[no_repell]);scene.write('mk_no_combos',[1]);scene.write('mk_dispatch_first',[p if mirror else 1-p])
        return 64 if mirror else 128
    def other_at(p,delta):
        points=[scene.q16(i)+(48<<16) for i in (0,1)];points[1-p]=points[p]+delta;scene.place_roots(points)
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for f in fighters:
        for p in (0,1):
            for mirror in (False,True):
                for corner in (False,True):
                    setup(f,p,mirror,100)
                    if corner:
                        lo,hi=scene.bounds();points=[0,0]
                        points[p]=(hi if mirror else lo)+(48<<16)+(-20 if mirror else 20)*65536+10001
                        points[1-p]=points[p]+(-100 if mirror else 100)*65536
                        scene.place_roots(points);scene.face_players()
                    for _ in range(10):field(p,2048,2048)
                    pair('mk_react_pending',p,18) # b_sweep -> cc_block_sweep
                    moving=1-p if corner else p;expected=[0,0]
                    expected[moving]=0x30000*((-1 if mirror else 1) if corner else (1 if mirror else -1))
                    for age in range(8):
                        field(p,2048,2048)
                        assert vector('mk_command_velocity')==expected,(f,p,mirror,corner,age,'block_shake must retain repell_one_of_us request')
                    field(p,2048,2048)
                    if not corner:expected[p]=0
                    assert vector('mk_command_velocity')==expected,'block_shake terminal stop_me stops only the blocker request'
                    cases.append(dict(test='blocked sweep retains callback through shake; terminal shake stops blocker only',fighter=f,player=p,mirror=mirror,corner=corner))
    print('Blocked sweep callback fields passed: 32 cases',flush=True)
    for f in fighters:
        for p in (0,1):
            for mirror in (False,True):
                forward=setup(f,p,mirror,50,0);requested=(-1 if mirror else 1)*0x66666;half=requested>>1
                for wake in range(6):
                    before=[scene.q16(i) for i in (0,1)];field(p,forward|1024)
                    assert [scene.q16(i)-before[i] for i in (0,1)]==[half,half],(f,p,mirror,wake,'repell must start from requested Run speed every field')
                expected=[0,0];expected[p]=requested
                assert vector('mk_command_velocity')==expected and vector('mk_object_velocity')==[half,half]
                scene.write('mk_no_repell',[255]);before=[scene.q16(i) for i in (0,1)];field(p,forward)
                assert [scene.q16(i)-before[i] for i in (0,1)]==expected and vector('mk_object_velocity')==expected,'repell must not change either requested velocity'
                cases.append(dict(test='Run body push restores requests instead of cumulative halving or idle drift',fighter=f,player=p,mirror=mirror))
                setup(f,p,mirror,40,0)
                for step in range(3):
                    before=[scene.q16(i) for i in (0,1)];field(p)
                    away=[0,0];away[p]=(1 if mirror else -1)*0x30000;away[1-p]=-away[p]
                    assert [scene.q16(i)-before[i] for i in (0,1)]==(away if step<2 else [0,0]),'forced repel leaked into the idle request'
                    assert vector('mk_command_velocity')==[0,0]
                cases.append(dict(test='forced overlap push changes actual velocity only',fighter=f,player=p,mirror=mirror))
                forward=setup(f,p,mirror);field(p,forward,camera=True)
                speed=(0x2ccc,0x2999,0x2666,0x2800)[fighters.index(f)]<<4;speed*=(-1 if mirror else 1)
                assert vector('mk_command_velocity')[p]==speed and vector('mk_object_velocity')[p]==0,'walking setter changed actual velocity before repell'
                run('mk_simulated');assert vector('mk_object_velocity')[p]==speed
                field(p,2,camera=True)
                assert not vector('mk_command_velocity')[p] and not vector('mk_object_velocity')[p],'ordinary punch stop_me did not clear both velocities'
                run('mk_simulated');cases.append(dict(test='set_x_vel and standing-punch stop_me have distinct pre-repell effects',fighter=f,player=p,mirror=mirror))
                for key in (2,32,2048,16):
                    setup(f,p,mirror);velocity('mk_command_velocity',p,0x12345);velocity('mk_object_velocity',p,-0x23457)
                    field(p,key,camera=True)
                    assert not vector('mk_command_velocity')[p]
                    assert vector('mk_object_velocity')[p]==(-0x23457 if key==16 else 0),'upright flight setter was confused with ground stop_me'
                    run('mk_simulated');cases.append(dict(test='duck/block stop both; upright flight changes request only',fighter=f,player=p,mirror=mirror,key=key))
                for move in ('run','backwalk','backflip'):
                    outward=setup(f,p,mirror);lo,hi=scene.bounds();edge=lo if mirror else hi;sign=-1 if mirror else 1
                    points=[0,0];points[p]=edge+(48<<16)-sign*65536+10001
                    points[1-p]=edge+(48<<16)+(sign*65536 if move=='run' else -sign*80*65536)+50001
                    scene.place_roots(points);scene.face_players();field(p,outward|(1024 if move=='run' else 0))
                    field(p,outward|(16 if move=='backflip' else 0))
                    assert vector('mk_object_velocity')[p]==0,'actual wall velocity did not stop'
                    requested=sign*(0x66666 if move=='run' else 0x33333 if move=='backflip' else 0x1ccc<<4)
                    assert vector('mk_command_velocity')[p]==requested,'wall clamp incorrectly stopped the requested velocity'
                    points=[scene.q16(i)+(48<<16) for i in (0,1)];points[p]=edge+(48<<16)-sign*10*65536+10001;scene.place_roots(points);before=scene.q16(p)
                    field(p,0 if move=='backflip' else outward)
                    assert scene.q16(p)-before==requested and vector('mk_object_velocity')[p]==requested,'requested motion did not resume inside the wall'
                    cases.append(dict(test='wall clamp affects actual velocity while process request survives',fighter=f,player=p,mirror=mirror,move=move))
                setup(f,p,mirror);lo,hi=scene.bounds();edge=lo if mirror else hi;sign=-1 if mirror else 1
                points=[0,0];points[p]=edge+(48<<16)+10001;points[1-p]=points[p]-sign*80*65536;scene.place_roots(points);scene.face_players();pair('mk_react_pending',p,9)
                field(p);field(p);assert vector('mk_object_velocity')[p]==0 and vector('mk_command_velocity')[p]==sign*0x19999
                points=[scene.q16(i)+(48<<16) for i in (0,1)];points[p]=edge+(48<<16)-sign*10*65536+10001;scene.place_roots(points);before=scene.q16(p);field(p)
                assert scene.q16(p)-before==sign*0x19999,'flight hit a permanent wall latch instead of preserving its request'
                cases.append(dict(test='uppercut flight resumes its request after a temporary wall stop',fighter=f,player=p,mirror=mirror))
                for actual in (0,-0x12345):
                    setup(f,p,mirror);pair('mk_react_pending',p,1);field(p)
                    for _ in range(8):field(p)
                    assert val('mk_react_age',p)==8
                    other_at(p,1 if mirror else -1);velocity('mk_object_velocity',p,actual);velocity('mk_command_velocity',p,0x76543)
                    field(p,camera=True);magnitude=abs(actual);expected=(magnitude-(magnitude>>6))*(-1 if mirror else 1)
                    assert vector('mk_command_velocity')[p]==expected and vector('mk_object_velocity')[p]==actual,'high-kick damping did not use live actual speed/fresh away direction'
                    run('mk_simulated');pair('mk_react_age',p,17);velocity('mk_object_velocity',p,0x23457);velocity('mk_command_velocity',p,0x23457)
                    field(p,camera=True)
                    assert vector('mk_command_velocity')[p]==0 and vector('mk_object_velocity')[p]==0,'high-kick stop_me failed at its tenth damping wake'
                    run('mk_simulated');cases.append(dict(test='high-kick live actual damping and exact stop_me boundary',fighter=f,player=p,mirror=mirror,actual=actual))
                for mode in ('entry-duck','late-duck','upright','diagonal'):
                    forward=setup(f,p,mirror);pair('mk_react_pending',p,9);field(p);r=reactions[fighters.index(f)]['reactions'][16]
                    pair('mk_react_age',p,r['getup']+2 if mode=='late-duck' else r['getup']-1);words('mk_prop_y',p,0);words('mk_jump_fraction',p,0);pair('mk_launch_height',p,0)
                    velocity('mk_command_velocity',p,0);velocity('mk_object_velocity',p,-0x23457)
                    key=32 if mode.endswith('duck') else 16|(forward if mode=='diagonal' else 0);field(p,key,camera=True)
                    assert vector('mk_object_velocity')[p]==(-0x23457 if mode in ('entry-duck','upright') else 0),'gup2 incorrectly added or omitted target stop_me'
                    requested=(0x33333*(-1 if mirror else 1)) if mode=='diagonal' else 0
                    assert vector('mk_command_velocity')[p]==requested
                    run('mk_simulated');cases.append(dict(test='direct getup transfer preserves actual velocity until target stop_me',fighter=f,player=p,mirror=mirror,mode=mode))
        print(f'Requested/actual movement boundaries passed: {f}',flush=True)
    for f in fighters:
        for p in (0,1):
            for mirror in (False,True):
                for actual in (-0x18001,0x1001,0):
                    setup(f,p,mirror);face=val('attack_facing',p);pair('mk_react_pending',p,178);field(p)
                    assert val('mk_reaction',p)==50 and val('attack_facing',p)==face
                    for _ in range(10):field(p)
                    assert val('mk_react_age',p)==10
                    # Each source half reads obj->oxvel, not p*_xvel; abs
                    # follows the signed shift. Change full-position side too.
                    other_at(p,1 if mirror else -1);velocity('mk_object_velocity',p,actual);velocity('mk_command_velocity',p,0x76543)
                    field(p,camera=True);half=abs(actual>>1);expected=-half if mirror else half
                    assert vector('mk_command_velocity')[p]==expected and vector('mk_object_velocity')[p]==actual,'Ken half used requested speed or took abs before signed shift'
                    assert val('attack_facing',p)==face,'Ken unexpectedly faced before its fresh away setter'
                    run('mk_simulated')
                    for _ in range(12):
                        if val('react_edge',p)&2:break
                        old=vector('mk_object_velocity')[p];field(p);expected=abs(old>>1)*(-1 if scene.q16(1-p)>scene.q16(p) else 1)
                        assert vector('mk_command_velocity')[p]==expected
                    else:raise AssertionError('Ken did not enter its mandatory dog sleep')
                    assert val('mk_reaction',p)==50
                    if actual==0x1001:
                        pair('mk_action',1-p,14);pair('mk_stun',1-p,250);words('mk_prop_y',1-p,-100);requested=vector('mk_command_velocity')[p]
                        for _ in range(3):
                            before=scene.q16(p);field(p)
                            assert val('mk_reaction',p)==50 and scene.q16(p)-before==requested and vector('mk_command_velocity')[p]==requested,'dog wait damped velocity again or ignored native opponent height'
                        words('mk_prop_y',1-p,0)
                    field(p);assert not val('mk_reaction',p) and vector('mk_command_velocity')[p]==0,'Ken final wait was omitted or extended'
                    cases.append(dict(test='Ken live signed half, unchanged facing and actual termination/dog sleep',fighter=f,player=p,mirror=mirror,actual=actual))
        print(f'Live Ken damping passed: {f}',flush=True)
    for slot,f in enumerate(fighters):
        p=slot&1;forward=setup(f,p,False);api.command(f'SET_INPUT {p} {forward|1024} 2000')
        for _ in range(12):
            run('mk_presented')
            if val('mk_running',p):break
        else:raise AssertionError('physical Run did not start before loader test')
        stage=2 if val('mk_stage')==1 else 1;scene.write('mk_stage',[stage])
        for _ in range(12):
            run('mk_presented')
            if val('mk_world_loaded')==stage and val('mk_loaded_music')==stage%3:break
        else:raise AssertionError('native stage/theme did not reload')
        assert val('mk_running',p) and vector('mk_command_velocity')[p]==0x66666,'FATFS loading overwrote the persistent request'
        api.command(f'CLEAR_INPUT {p}');cases.append(dict(test='stage/theme SD loading preserves both requested velocities',fighter=f,player=p))
    assert raw('__bss_end',16)==bytes([165])*16,'velocity stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
