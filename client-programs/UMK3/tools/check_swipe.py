"""Native Kano swipe command, collision, priority and recovery on linked AVR."""
import json,struct
from pathlib import Path
from native_fixture import Scene
from source_damage_freeze import display_damage


def exercise(api,symbols,reset):
    out=Path(__file__).resolve().parents[1]/'build/actors';scene=Scene(api,symbols);cases=[]
    s=json.loads((out/'swipe.json').read_text());native=json.loads((out/'reactions.json').read_text())['fighters']
    def raw(n,c=2):return scene.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0):return struct.unpack('<HH',raw(n,4))[p]
    def pair(n,p,v):b=list(raw(n));b[p]=v;scene.write(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;scene.write(n,struct.pack('<HH',*b))
    def vector(n,p):return struct.unpack('<ii',raw(n,8))[p]
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(p=0,key=0,other=0,camera=False):
        run('mk_input_ready');keys=[0,0];keys[p]=key;keys[1-p]=other;scene.write('mk_input_raw',struct.pack('<HH',*keys));run('mk_camera_ready' if camera else 'mk_simulated')
    def setup(p,mirror,gap=180,first=None,victim=1):
        reset(1,mirror);t=1-p
        for name in ('mk_fighter','mk_roster','oldfighter'):pair(name,t,victim)
        base=scene.camera()>>16;points=[0,0];points[p]=(base+(220 if mirror else 100))*65536+10001;points[t]=points[p]+(-gap if mirror else gap)*65536
        scene.place_roots(points);scene.face_players();scene.write('mk_no_repell',[255]);scene.write('mk_no_combos',[1]);scene.write('mk_dispatch_first',[p if first is None else first])
    def history(p,mirror,age=2):
        words('motion_history',p,0x23 if mirror else 0x21);pair('motion_age',p,30);pair('motion_total',p,age);pair('motion_last_age',p,0)
    def begin(p,mirror,other=0):
        history(p,mirror);before=word('audio_effects');field(p,2,other)
        assert val('mk_action',p)==13 and val('mk_action_tick',p)==1,'native down/forward HP did not start swipe'
        assert word('audio_effects')==before+1 and val('audio_sfx_last')==67,'swipe must play ochar_sound(0), not thrown-knife sound'
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    # Every owner picture and the exact ordinary-control return, both players/faces.
    for p in (0,1):
        for mirror in (False,True):
            setup(p,mirror);begin(p,mirror);start=scene.q16(p)
            for age in range(46):
                if age:field(p)
                assert val('mk_action',p)==13 and val('mk_action_tick',p)==age+1
                assert word('mk_dispatch_pose',p)==s['frames'][age],(p,mirror,age,'draw picture',word('mk_dispatch_pose',p),s['frames'][age],list(raw('mk_skill_step')),list(raw('mk_strike_kind')),list(raw('mk_reaction')),list(raw('mk_psx_animation')))
                assert val('native_power',p)==(4 if age<22 else 0),(age,'anti-air power boundary')
                assert val('mk_no_block',p)==1 and scene.q16(p)==start
            field(p);assert not val('mk_action',p) and not val('mk_no_block',p) and not val('native_power',p),'terminal wake did not run reaction_exit'
            assert word('mk_dispatch_pose',p)==s['frames'][-1],'JOY_ENTRY must retain last swipe picture'
            field(p,2);assert val('mk_action',p)==1,'first live ordinary close after JOY_ENTRY refused'
            cases.append(dict(test='all46 owner fields, native sound, power and first live47 control',player=p,mirror=mirror))
            for age in (45,46):
                setup(p,mirror);begin(p,mirror)
                while val('mk_action_tick',p)<age:field(p)
                field(p,2);assert (val('mk_action',p)==13)==(age==45),'last-picture/entry close bypassed disabled vector'
                field(p);assert not val('mk_action',p),'busy close was buffered across reaction_exit'
                cases.append(dict(test='last drawable/terminal wake input is not buffered',player=p,mirror=mirror,age=age))
            for extra,age,accepted in ((0,23,True),(0,25,False),(1,2,False),(256,2,True),(512,2,False),(2048,2,False)):
                setup(p,mirror);history(p,mirror,age);field(p,2|extra)
                assert (val('mk_action',p)==13)==accepted,(p,mirror,extra,age,'command legality/window')
                cases.append(dict(test='SMOVE legal buttons and timestamp window',player=p,mirror=mirror,extra=extra,age=age))
    print('Native swipe pictures, command and control boundaries passed',flush=True)
    # Actual source strike hits all supported native hurt-box directories.
    for f in (1,2,3,5):
        for p in (0,1):
            for mirror in (False,True):
                for first in (p,1-p):
                    for mode in ('hit','block','protected','air'):
                        setup(p,mirror,60,first,f);t=1-p;held=2048 if mode=='block' else 0
                        begin(p,mirror,held)
                        for _ in range(5):field(p,other=held)
                        assert not word('mk_hits',p) and not word('mk_blocks',t),'swipe checked before field6'
                        if mode=='protected':pair('mk_damage_scale',t,2)
                        if mode=='air':
                            pair('mk_action',t,14);pair('mk_stun',t,250);words('frozen_pose',t,word('mk_dispatch_pose',t));words('mk_prop_y',t,-10);pair('mk_launch_height',t,6)
                        field(p,other=held)
                        expected=3 if mode=='block' else 6 if mode=='protected' else 26
                        assert (word('mk_damage',t),val('mk_psx_fraction',t))==display_damage(expected),(f,p,mirror,first,mode,'native damage')
                        assert word('mk_hits',p)==(mode!='block') and word('mk_blocks',t)==(mode=='block')
                        assert word('mk_dispatch_pose',p)==s['frames'][6],'collision must not add an extra startup picture hold'
                        wanted=16 if mode=='block' else 14 if mode=='air' else 54
                        assert (val('mk_reaction',t) if first==p else val('mk_react_pending',t))==wanted,(mode,'native reaction/dispatch order')
                        for _ in range(40):field(p,other=held)
                        assert not val('mk_action',p) and word('mk_hits',p)==(mode!='block') and word('mk_blocks',t)==(mode=='block'),'single strike/recovery changed on contact'
                        cases.append(dict(test='single field6 source strike, damage, victim callback and unchanged owner recovery',victim=f,player=p,mirror=mirror,first=first,mode=mode))
        print(f'Native swipe hit/block/air/protection passed: victim {f}',flush=True)
    # Stumble's second setter uses live opponent side, after eight sleeps.
    for slot,f in enumerate((1,2,3,5)):
        for p in (0,1):
            for mirror in (False,True):
                setup(p,mirror,victim=f);pair('mk_fighter',p,f);pair('mk_roster',p,f);pair('oldfighter',p,f)
                pair('mk_react_pending',p,54);r=native[slot]['reactions'][106];start=scene.q16(p);away=1 if mirror else -1
                for age in range(8):
                    field(p);assert val('mk_reaction',p)==54 and val('mk_react_age',p)==age
                    assert vector('mk_command_velocity',p)==away*0x4cccc
                    assert word('mk_dispatch_pose',p)==r['stream'][age][0]
                assert scene.q16(p)-start==away*8*0x4cccc,'first eight swipe-reaction velocities'
                points=[scene.q16(i)+(48<<16) for i in (0,1)];points[1-p]=points[p]+away*100*65536;scene.place_roots(points);pair('react_edge',p,1)
                field(p);assert vector('mk_command_velocity',p)==-away*0x33333 and not val('react_edge',p)&1,'stumble_back_vel must read fresh side and supersede combo stop'
                for _ in range(r['length']-8):field(p)
                assert not val('mk_reaction',p) and not vector('mk_command_velocity',p),'reaction_exit must stop the stumble'
                cases.append(dict(test='eight-field hold, live away setter and full native stumble return',fighter=f,player=p,mirror=mirror))
    # Probe air_strike before/after owner power clears, in both visit orders.
    for p in (0,1):
        for mirror in (False,True):
            for first in (p,1-p):
                for age in (0,21,22,23):
                    setup(p,mirror,180,first);t=1-p
                    if age:
                        begin(p,mirror)
                        while val('mk_action_tick',p)<age:field(p)
                        pair('mk_hit_latched',p,1)
                    else:history(p,mirror)
                    points=[scene.q16(i)+(48<<16) for i in (0,1)];points[t]=points[p]+(-60 if mirror else 60)*65536;scene.place_roots(points)
                    # An active ordinary air punch, with native roots held at
                    # ground level to isolate the priority comparison.
                    pair('mk_action',t,8);pair('mk_action_tick',t,7);pair('mk_button_mode',t,0);pair('mk_skill_step',t,0)
                    field(p,2 if not age else 0)
                    blocked=(age<22 and (age!=0 or first==p)) or (age==22 and first!=p)
                    assert bool(word('mk_hits',t))!=blocked,(p,mirror,first,age,'air_strike strict power/visit-order boundary',list(raw('native_power')),word('mk_hits',t))
                    cases.append(dict(test='air_strike priority entry and power-clear visit order',player=p,mirror=mirror,first=first,age=age,suppressed=blocked))
    for p in (0,1):
        for mirror in (False,True):
            for pending in (1,255,178):
                setup(p,mirror);begin(p,mirror);pair('mk_react_pending',p,pending)
                field(p)
                assert val('native_power',p)==(4 if pending==178 else 0),'reaction chores versus bare Ken power retention'
                cases.append(dict(test='ordinary reaction/freeze clears power; bare Ken preserves',player=p,mirror=mirror,pending=pending))
    assert raw('__bss_end',16)==bytes([165])*16,'swipe stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
