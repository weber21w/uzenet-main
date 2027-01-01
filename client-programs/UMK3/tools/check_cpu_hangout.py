"""Native CPU stance wait against original C and supplied raw stance heaps."""
import ctypes,json,os,struct
from native_fixture import Scene
from native_picture import asset_dir
from test_source_cpu_stance import NativeDroneStance,Trace
from test_source_cpu_entry import NativeEntry
from test_source_cpu_random import State

def exercise(api,symbols,reset):
    NativeDroneStance.setUpClass();NativeEntry.setUpClass()
    try:return _exercise(api,symbols,reset,NativeDroneStance,NativeEntry.lib)
    finally:NativeEntry.tearDownClass();NativeDroneStance.tearDownClass()

def _exercise(api,symbols,reset,source,entry):
    s=Scene(api,symbols);cases=[];out=asset_dir()
    ground=json.loads((out/'ground.json').read_text())['fighters']
    art=json.loads((out/'reactions.json').read_text())['fighters']
    def raw(n,size=2):return s.raw(n,size)
    def one(n,p,v):a=bytearray(raw(n));a[p]=v;s.store(n,a)
    def word(n,p,v):a=list(struct.unpack('<HH',raw(n,4)));a[p]=v&65535;s.store(n,struct.pack('<HH',*a))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def input():run('mk_input_ready');s.store('mk_input_raw',bytes(4))
    def field():input();run('mk_simulated')
    def picture():return struct.unpack('<HH',raw('mk_dispatch_pose',4))[1]
    def remaining():return int.from_bytes(raw('cpu_native_move',2),'little')
    def assert_picture(slot,trace,t,context):
        actual=art[slot]['frames'][picture()]
        assert actual==trace.poses[t+1],(context,t,hex(actual),hex(trace.poses[t+1]),raw('mk_idle_age').hex())
    chosen=[]
    for n in range(1,4096):
        rng=State(n,2,3)
        if entry.source_hangout_check(ctypes.byref(rng),4,2):
            duration=entry.source_hangout_duration(ctypes.byref(rng),2);chosen.append(((n,2,3),duration,bytes(rng)))
            if len(chosen)==8:break
    assert len(chosen)==8
    def setup(slot,f,mirror,first,age,seed):
        reset(f,mirror);s.store('mk_no_repell',[255]);s.store('mk_no_combos',[1]);s.store('mk_dispatch_first',[first])
        cpu=s.limits()['left']+190;s.place_roots([(cpu+(-120 if mirror else 120))<<16,cpu<<16]);s.face_players()
        for n in ('cpu_native_unbound','cpu_native_leaf','cpu_native_moving','cpu_native_entry'):s.store(n,[0])
        s.store('cpu_native_move',bytes(6));s.store('cpu_native_rapid',bytes(4));s.store('cpu_native_seeded',[1]);s.store('cpu_native_hangouts',[2]);s.store('cpu_native_rng',bytes(State(*seed)));s.store('mk_game_mode',[0])
        if 'mk_difficulty' in symbols:s.store('mk_difficulty',[1])
        one('mk_idle_age',1,age);one('oldmotion',1,0);one('oldfighter',1,f)
        word('native_walk_saved',1,ground[slot]['states']['0']['poses'][0]|(int(mirror)<<15))
        return cpu
    active=(1,) if os.environ.get('UMK3_CPU_HANGOUT_SMOKE') else (1,2,3,5,6,4,7,8)
    for slot,f in enumerate(active):
        heap=ctypes.create_string_buffer(source.fighters[slot].data);g=ground[slot]['states']['0'];rate=g['rate'];period=g['length'];start=source.fighters[slot].u32(0)
        for mirror in (False,True):
            for age in (0,1,rate,period-rate+1,period):
                first=(slot+age+int(mirror))&1;seed,duration,rng=chosen[slot]
                setup(slot,f,mirror,first,age,seed)
                trace=Trace();previous=start+(((age-1)//rate)+1)*4 if age else 0
                source.lib.source_drone_stance(heap,ground[slot]['character'],previous,min(255,period*2+1),ctypes.byref(trace))
                field()
                assert raw('cpu_native_entry',1)==b'\x0d' and not raw('cpu_native_unbound',1)[0],(f,mirror,age,'wait must own the first sleep',raw('cpu_native_unbound',1).hex())
                assert remaining()==duration and raw('cpu_native_hangouts',1)==b'\x01' and raw('cpu_native_rng',6)==rng
                assert_picture(slot,trace,0,(f,mirror,age))
                for t in range(1,4):
                    field();assert remaining()==duration-t and raw('cpu_native_entry',1)==b'\x0d'
                    assert raw('cpu_native_rng',6)==rng and raw('mk_button_mode')[1]==0
                    assert_picture(slot,trace,t,(f,mirror,age))
                cases.append(dict(test='raw stance cursor and ordered first four sleeps',fighter=f,mirror=mirror,dispatch_first=first,previous_stance_age=age,source_duration=duration,source_rng_matches=True))
            seed,duration,rng=chosen[slot];setup(slot,f,mirror,slot&1,0,seed)
            trace=Trace();source.lib.source_drone_stance(heap,ground[slot]['character'],0,duration,ctypes.byref(trace))
            for t in range(duration):
                field();assert remaining()==duration-t and raw('cpu_native_entry',1)==b'\x0d'
                assert raw('cpu_native_rng',6)==rng;assert_picture(slot,trace,t,(f,mirror,'full wait'))
            input();run('CpuEntryAttack');regs=api.command('READ_REGS')
            assert regs['regs'][22]==1 and remaining()==0 and raw('cpu_native_entry',1)==b'\0','Final sleep must return directly to NORMAL'
            assert_picture(slot,trace,duration-1,(f,mirror,'retained final wait image'))
            run('mk_simulated')
            cases.append(dict(test='complete source duration and same-wake NORMAL return',fighter=f,mirror=mirror,source_duration=duration,source_rng_matches=True))
        print('Native hangout pictures and duration passed:',f,flush=True)
    # Boundary transfers use one fighter; all eight raw cursor/rate paths above.
    for mirror in (False,True):
        for first in (0,1):
            seed,duration,rng=chosen[0];cpu=setup(0,1,mirror,first,0,seed);field()
            s.place_roots([(cpu+(120 if mirror else -120))<<16,cpu<<16]);field()
            assert raw('cpu_native_entry',1)==b'\x0c' and not raw('cpu_native_unbound',1)[0]
            saved=struct.unpack('<HH',raw('native_walk_saved',4))[1]
            assert (saved&32767)==ground[0]['states']['0']['poses'][1] and (saved>>15)==int(mirror)
            assert raw('cpu_native_rng',6)==rng
            cases.append(dict(test='facing change transfers to turnaround with current wait image',mirror=mirror,dispatch_first=first))
            for wake in (1,2,3):
                setup(0,1,mirror,first,0,seed)
                for _ in range(wake):field()
                one('mk_action',0,1);one('mk_strike_kind',0,0);one('mk_action_tick',0,0);field()
                assert raw('cpu_native_unbound',1)==b'\xa3' and raw('cpu_native_entry',1)==b'\0'
                cases.append(dict(test='beware on each wait wake stays explicit for unbound counter',mirror=mirror,dispatch_first=first,wake=wake))
            setup(0,1,mirror,first,0,seed);field();s.store('mk_react_pending',[0,3]);field()
            assert raw('cpu_native_entry',1)==b'\0' and raw('mk_reaction')[1]==3 and not raw('cpu_native_unbound',1)[0]
            cases.append(dict(test='incoming reaction cancels wait',mirror=mirror,dispatch_first=first))
            setup(0,1,mirror,first,0,seed);field();s.store('mk_round_state',[5]);s.store('mk_round_winner',[1]);one('mk_damage',0,100);field()
            assert raw('cpu_native_unbound',1)==b'\xa2' and raw('cpu_native_entry',1)==b'\0'
            cases.append(dict(test='winner on intermediate wake stays explicit for unbound winner transfer',mirror=mirror,dispatch_first=first))
            setup(0,1,mirror,first,0,seed);field()
            # Shorten only the remaining sleep count to isolate its boundary.
            s.store('cpu_native_move',b'\x01\0'+raw('cpu_native_move',6)[2:])
            one('mk_action',0,1);one('mk_strike_kind',0,0);one('mk_action_tick',0,0)
            input();run('CpuEntryAttack');regs=api.command('READ_REGS')
            assert regs['regs'][22]==1 and remaining()==0 and raw('cpu_native_entry',1)==b'\0','Final wait wake queried the threat before entering NORMAL'
            run('mk_simulated');assert raw('cpu_native_unbound',1)==b'\xa3'
            cases.append(dict(test='final wake enters NORMAL before another wait query',mirror=mirror,dispatch_first=first,remaining_sleep_count_injected=True))
    return dict(passed=True,cases=cases,full_roster=len(active)==8,production_ready=False,scope='Injected native entry over eight supplied stance heaps; original C supplies setup, cursor retention, first animation before sleep, full randomized duration/RNG and same-wake return. Both directions, both visit orders, turnaround handoff, threat and incoming reaction boundaries. Other defensive counters, winner transfer scripts, reacting wait and natural matches remain separate.')
