"""MKJOY Run process sleeps and MKINIT post-dispatch turbo update on the AVR.

The expected positions, wake images and stamina fields come from run_setup,
JRUN3/reduce_turbo_bar/JOYR7, init_anirate and update_bar_common, rather than
from a generated Run timeline or the runtime's RunStep implementation.
"""
import json,struct
from pathlib import Path
from native_picture import asset_dir
from native_fixture import Scene
from source_run import image as run_image


def exercise(api,symbols,reset):
    out=asset_dir();scene=Scene(api,symbols)
    native=json.loads((out/'reactions.json').read_text())['fighters'];run_data=json.loads((out/'run.json').read_text())['fighters'];ground_data=json.loads((out/'ground.json').read_text())['fighters'];cases=[]
    def raw(n,c=2):return scene.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0):return struct.unpack('<HH',raw(n,4))[p]
    def pair(n,p,v):b=list(raw(n));b[p]=v;scene.write(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;scene.write(n,struct.pack('<HH',*b))
    def velocity(p):return struct.unpack('<ii',raw('mk_run_velocity',8))[p]
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(p=0,key=0,probe=False):
        run('mk_input_ready');keys=[0,0];keys[p]=key;scene.write('mk_input_raw',struct.pack('<HH',*keys))
        if probe:
            t=1-p;pair('mk_projectile',t,{1:2,2:3,3:4,4:15,5:6,6:7,7:17,8:18}[val('mk_fighter',t)]);pair('mk_projectile_age',t,10);pair('mk_projectile_flip',t,0)
            words('mk_projectile_x',t,(scene.camera()>>16)+160);words('mk_projectile_y',t,-1000)
        run('mk_simulated')
    def setup(f,p,mirror,first=0,gap=180,air=True):
        reset(f,mirror);base=scene.camera()>>16;points=[0,0];points[p]=(base+(240 if mirror else 60))<<16;points[1-p]=points[p]+((-gap if mirror else gap)<<16)
        points[p]+=59321;points[1-p]+=2117;scene.place_roots(points);scene.face_players();scene.write('mk_no_repell',[255]);scene.write('mk_dispatch_first',[first])
        pair('mk_action',1-p,14);pair('mk_stun',1-p,250);words('mk_prop_y',1-p,-180 if air else 0)
        return 64 if mirror else 128
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for slot,f in enumerate((1,2,3,5,6,4,7,8)):
        frames=native[slot]['animations'][39];rate=run_data[slot]['rate']
        for p in (0,1):
            for mirror in (False,True):
                for stamina,delay in [(48,0),(20,0),(20,3)]:
                    forward=setup(f,p,mirror,1-p);pair('mk_stamina',p,stamina);pair('mk_run_delay',p,delay)
                    previous=word('mk_dispatch_pose',p);x=scene.q16(p);v=(-1 if mirror else 1)*0x66666
                    field(p,forward|1024,True)
                    assert val('mk_running',p) and val('mk_run_tick',p)==0,'run_setup did not stop at first sleep'
                    held=word('native_walk_saved',p)&32767
                    assert word('mk_dispatch_pose',p)==held and word('mk_collision_frame',p)==previous,'run_setup changed the object picture before first wake'
                    x=scene.integrate(x,v)
                    assert scene.q16(p)==x and velocity(p)==v,'run_setup must move before draining'
                    expected_stamina=stamina+(not delay and stamina<48);expected_delay=max(0,delay-1)
                    assert val('mk_stamina',p)==expected_stamina and val('mk_run_delay',p)==expected_delay,(f,p,mirror,'first turbo update')
                    for wake in range(1,9):
                        # Releasing only Run cannot stop an existing Run.
                        old_picture=held if wake==1 else frames[((wake-2)//rate)%len(frames)]
                        field(p,forward,True);expected_stamina-=1;x=scene.integrate(x,v)
                        assert scene.q16(p)==x and velocity(p)==v,(f,p,mirror,wake,'native run velocity')
                        assert val('mk_run_tick',p)==wake and val('mk_stamina',p)==expected_stamina and val('mk_run_delay',p)==39,(f,p,mirror,wake,'sleep/drain/post-dispatch delay')
                        assert word('mk_dispatch_pose',p)==frames[((wake-1)//rate)%len(frames)],(f,p,mirror,wake,'init_anirate first wake / picture rate')
                        assert word('mk_collision_frame',p)==old_picture,'earlier projectile did not see preceding object image'
                    before=scene.q16(p);field(p,0);expected_stamina-=1
                    assert not val('mk_running',p) and val('mk_stamina',p)==expected_stamina and val('mk_run_delay',p)==39,'JRUN3 must drain before processing direction release'
                    assert scene.q16(p)==before and val('mk_movement_done',p)==3,'Run release must stop and enter stance sleep'
                    assert word('native_walk_saved',p)&32767==frames[(8//rate)%len(frames)],'Run release failed to retain its next_anirate picture'
                    field(p,forward|1024);x=scene.integrate(x,v)
                    assert val('mk_running',p) and val('mk_run_tick',p)==0 and val('mk_stamina',p)==expected_stamina and val('mk_run_delay',p)==38
                    assert scene.q16(p)==x,'stance first wake did not enter new Run'
                    cases.append(dict(test='Run setup/wake/release/return picture, velocity and turbo ordering',fighter=f,player=p,mirror=mirror,initial_stamina=stamina,initial_delay=delay))
        print(f'Native Run process and post-dispatch turbo fields passed for fighter {f}',flush=True)
    for slot,f in enumerate((1,2,3,5,6,4,7,8)):
        for mirror in (False,True):
            p=int(mirror);forward=setup(f,p,mirror,1-p);field(p,forward|1024)
            held=word('native_walk_saved',p)&32767;x=scene.q16(p);v=velocity(p)
            for wake in range(1,50):
                old=held if wake==1 else run_image(run_data[slot],wake-1,run_data[slot]['rate'])
                field(p,forward,True)
                assert word('mk_collision_frame',p)==old,'pre-visit Run hurt image changed at loop boundary'
                expected=run_image(run_data[slot],wake,run_data[slot]['rate'])
                displayed=expected
                if wake==49 and int(mirror)!=int(scene.q16(p)>=scene.q16(1-p)):
                    assert val('mk_stance',p)==8 and word('native_walk_saved',p)&32767==expected,'Run stop must capture next_anirate then enter required turn before sleeping'
                    displayed=ground_data[slot]['states']['8']['poses'][0]&32767
                assert word('mk_dispatch_pose',p)==displayed,(f,mirror,wake,'native run cursor/warmup/loop or immediate return turn',word('mk_dispatch_pose',p),displayed)
                if wake<=48:
                    lo,hi=scene.bounds()
                    if x>>16<=lo>>16:v=max(0,v)
                    elif x>>16>=hi>>16:v=min(0,v)
                    x=scene.integrate(x,v)
                    assert scene.q16(p)==x and val('mk_stamina',p)==48-wake and val('mk_running',p)
                else:assert not val('mk_running',p) and val('mk_stamina',p)==0 and scene.q16(p)==x,'zero-energy wake must retain its next_anirate image but stop movement'
            cases.append(dict(test='complete Run energy lifetime and original animation loop target, including Sonya lead-in',fighter=f,mirror=mirror,fields=50))
    for p in (0,1):
        for mirror in (False,True):
            forward=setup(1,p,mirror);pair('mk_stamina',p,1)
            field(p,forward|1024);assert val('mk_stamina',p)==2 and val('mk_running',p),'first setup sleep must permit native global refill'
            field(p,forward|1024);assert val('mk_stamina',p)==1 and val('mk_running',p)
            field(p,forward|1024);assert val('mk_stamina',p)==0 and val('mk_running',p),'last stamina reduction must still permit one final Run field'
            before=scene.q16(p);field(p,forward|1024)
            assert not val('mk_running',p) and val('mk_stamina',p)==0 and val('mk_run_delay',p)==39 and scene.q16(p)==before,'zero-on-entry Run must stop'
            for _ in range(3):field(p,forward|1024);assert not val('mk_running',p) and val('mk_stamina',p)==0 and val('mk_run_delay',p)==39
            field(p,0);assert val('mk_run_delay',p)==38
            for _ in range(38):field(p,0)
            assert val('mk_run_delay',p)==0 and val('mk_stamina',p)==0
            field(p,0);assert val('mk_stamina',p)==1,'refill began at wrong post-dispatch field'
            cases.append(dict(test='last stamina Run field, exhausted held Run and exact refill delay',player=p,mirror=mirror))
            forward=setup(1,p,mirror);field(p,forward|1024);field(p,forward|1024)
            before=val('mk_stamina',p);field(p,forward|2)
            assert val('mk_action',p)==1 and not val('mk_running',p) and val('mk_stamina',p)==before and val('mk_run_delay',p)==38,'button fastxfer must supersede Run drain'
            cases.append(dict(test='attack fastxfer interrupts Run before stamina reduction',player=p,mirror=mirror))
            forward=setup(1,p,mirror);field(p,forward|1024);before=val('mk_stamina',p);field(p,forward|16)
            assert val('mk_native_jump',p) and not val('mk_running',p) and val('mk_stamina',p)==before,'angle_scan must jump before stamina reduction'
            cases.append(dict(test='Run angle_scan precedes next_anirate and stamina drain',player=p,mirror=mirror))
            forward=setup(1,p,mirror);field(p,forward|1024);before=val('mk_stamina',p);field(p,192)
            assert bool(val('mk_running',p))!=mirror and val('mk_stamina',p)==before-1,'JRUN5 must resolve Right before Left'
            cases.append(dict(test='both horizontal directions use native Right priority after draining',player=p,mirror=mirror))
            # A return from a real native landing must enter stance's initial
            # sleep before held Run can dispatch from JOY_STANCE_LOOP.
            forward=setup(1,p,mirror);pair('mk_native_jump',p,1);pair('mk_jump_fields',p,40);pair('mk_movement_step',p,45);pair('jump_dx',p,0)
            before=scene.q16(p);field(p,forward|1024)
            assert val('mk_native_jump',p) and not val('mk_running',p) and val('mk_stamina',p)==48
            field(p,forward|1024)
            assert not val('mk_native_jump',p) and not val('mk_running',p) and val('mk_stamina',p)==48 and scene.q16(p)==before,'landing return skipped stance first sleep'
            field(p,forward|1024)
            assert val('mk_running',p) and val('mk_stamina',p)==48 and scene.q16(p)!=before,'held Run did not begin at stance wake'
            field(p,forward|1024);assert val('mk_stamina',p)==47 and val('mk_run_delay',p)==39
            cases.append(dict(test='landing return sleep then Run setup sleep precede first drain',player=p,mirror=mirror))
    for p in (0,1):
        for mirror in (False,True):
            for follow in ('up','release','back'):
                forward=setup(1,p,mirror);back=128 if mirror else 64
                field(p,forward);assert val('oldmotion',p)==2
                before=scene.q16(p)
                key=(forward|16 if follow=='up' else 0 if follow=='release' else back)|1024
                field(p,key)
                assert val('mk_running',p) and not val('mk_native_jump',p) and val('mk_run_tick',p)==0 and val('mk_stamina',p)==48,'WALKWAKE must check Run before angle_scan, facing or release'
                assert scene.q16(p)-before==(-1 if mirror else 1)*0x66666
                field(p,key&~1024)
                if follow=='up':assert val('mk_native_jump',p) and val('mk_stamina',p)==48
                else:assert not val('mk_running',p) and val('mk_stamina',p)==47
                cases.append(dict(test='forward Walk checks Run before jump or original direction release',player=p,mirror=mirror,input=follow))
            forward=setup(1,p,mirror);back=128 if mirror else 64;field(p,forward)
            points=[scene.q16(i)+(48<<16) for i in (0,1)];points[1-p]=points[p]+((100 if mirror else -100)<<16);scene.place_roots(points)
            before=scene.q16(p);face=val('attack_facing',p);field(p,forward|1024)
            assert val('mk_running',p) and val('attack_facing',p)==face and scene.q16(p)-before==(1 if mirror else -1)*0x66666,'Run setup must precede walking turn and select velocity from full current opponent position'
            field(p,forward)
            assert not val('mk_running',p) and val('mk_stamina',p)==47,'JRUN5 must compare actual away-running velocity'
            cases.append(dict(test='walking crossover enters Run before turning and keeps original object face',player=p,mirror=mirror))
            forward=setup(1,p,mirror);back=128 if mirror else 64;field(p,back)
            for _ in range(3):
                before=scene.q16(p);field(p,192|1024)
                assert not val('mk_running',p) and val('oldmotion',p)==1 and scene.q16(p)-before==(1 if mirror else -1)*(0x1ccc<<4),'backward walking must retain original key and cannot enter Run'
            cases.append(dict(test='backward walking retains its original key when both directions and Run are held',player=p,mirror=mirror))
            forward=setup(1,p,mirror);field(p,forward);pair('mk_stamina',p,0);pair('mk_run_delay',p,0)
            field(p,forward|16|1024)
            assert val('mk_native_jump',p) and not val('mk_running',p) and val('mk_stamina',p)==0 and val('mk_run_delay',p)==39,'failed empty Run lookup must set raise delay before angle_scan'
            cases.append(dict(test='empty Walk Run check sets turbo delay before jumping',player=p,mirror=mirror))
    for p in (0,1):
        for mirror in (False,True):
            forward=setup(1,p,mirror,air=False,gap=50);points=[scene.q16(i)+(48<<16) for i in (0,1)];points[1-p]=points[p]+((-50 if mirror else 50)<<16);scene.place_roots(points);scene.write('mk_no_repell',[0]);v=(-1 if mirror else 1)*0x66666
            for wake in range(5):
                before=[scene.q16(i) for i in (0,1)];field(p,forward|1024)
                assert velocity(p)==v>>1 and [scene.q16(i)-before[i] for i in (0,1)]==[v>>1,v>>1],(p,mirror,wake,'repell starts from the full request each wake')
            scene.write('mk_no_repell',[255]);before=scene.q16(p);field(p,forward)
            assert scene.q16(p)-before==v and velocity(p)==v,'Run did not restore its request after leaving repell'
            cases.append(dict(test='body repell halves actual Run speed without changing either request',player=p,mirror=mirror))
            forward=setup(1,p,mirror);lo,hi=scene.bounds();edge=lo if mirror else hi
            points=[0,0];points[p]=edge+(48<<16)+(0x10000 if mirror else -0x10000)+59321;points[1-p]=edge+(48<<16)+2117;scene.place_roots(points);scene.face_players()
            start=scene.q16(p);field(p,forward|1024);expected=scene.integrate(start,(-1 if mirror else 1)*0x66666)
            assert scene.q16(p)==expected,(p,mirror,'native one-field wall overshoot missing',scene.q16(p),expected,val('mk_running',p),val('mk_stance',p),val('attack_facing',p))
            field(p,forward);assert not velocity(p) and val('mk_running',p),'wall must stop velocity while Run process continues'
            field(p,192);assert val('mk_running',p) and not velocity(p),'JRUN5 compares actual stopped velocity with conflicting directions'
            points=[(scene.q16(i)+(48<<16)) for i in (0,1)];points[p]+=(-1 if not mirror else 1)*10*65536;scene.place_roots(points);before=scene.q16(p)
            field(p,forward);assert scene.q16(p)-before==(-1 if mirror else 1)*0x66666 and velocity(p)==(-1 if mirror else 1)*0x66666,'Run request did not resume after placement away from wall'
            cases.append(dict(test='wall clamp stops actual velocity and preserves the Run request; JRUN5 reads actual',player=p,mirror=mirror))
    assert raw('__bss_end',16)==bytes([165])*16,'native Run stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
