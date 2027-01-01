"""Linked reacting wait/backoff against source clocks, predicates and heaps."""
import ctypes,json,os,struct
from native_fixture import Scene
from native_picture import asset_dir
from test_source_cpu_stance import NativeDroneStance,Trace as StanceTrace
from test_source_cpu_backoff import NativeBackoffPictures,Trace as BackTrace
from test_source_cpu_random import State
from test_source_cpu_attack import NativeAttack,Input

def exercise(api,symbols,reset):
    NativeDroneStance.setUpClass();NativeBackoffPictures.setUpClass();NativeAttack.setUpClass()
    try:return _exercise(api,symbols,reset,NativeDroneStance,NativeBackoffPictures,NativeAttack.lib)
    finally:NativeAttack.tearDownClass();NativeBackoffPictures.tearDownClass();NativeDroneStance.tearDownClass()

def _exercise(api,symbols,reset,stance,back,attack):
    s=Scene(api,symbols);out=asset_dir();cases=[]
    ground=json.loads((out/'ground.json').read_text())['fighters'];art=json.loads((out/'reactions.json').read_text())['fighters']
    initial_rng=bytes(State(1,2,3))
    def raw(n,z=2):return s.raw(n,z)
    def one(n,i,v):a=bytearray(raw(n));a[i]=v;s.store(n,a)
    def word(n,i,v):a=list(struct.unpack('<HH',raw(n,4)));a[i]=v&65535;s.store(n,struct.pack('<HH',*a))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def input():run('mk_input_ready');s.store('mk_input_raw',bytes(4))
    def field():input();run('mk_simulated')
    def remain():return int.from_bytes(raw('cpu_native_move',2),'little')
    def picture():return struct.unpack('<HH',raw('mk_dispatch_pose',4))[1]
    def cpu_root():return s.q16(1)+(48<<16)
    def inject(distance,mirror,kind=0,cpu=None):
        if cpu is None:cpu=cpu_root()
        s.place_roots([cpu+((-distance if mirror else distance)<<16),cpu])
        one('mk_reaction',0,kind+1);one('mk_action',0,3);one('mk_react_age',0,0)
        # Scripted opponent visits supply the predicate and queried distance;
        # retain the CPU's actual velocity and integration unchanged.
        for n in ('mk_command_velocity','native_velocity','object_velocity'):
            if n in symbols:s.store(n,bytes(4))
    def begin_wake(distance,mirror,kind=0,cpu=None):
        input();run('CpuStep');inject(distance,mirror,kind,cpu)
        return cpu_root()
    def finish():run('mk_simulated')
    def setup(slot,f,mirror,first,age,distance,kind=0):
        reset(f,mirror);s.store('mk_game_mode',[1]);s.store('mk_no_repell',[255]);s.store('mk_no_combos',[1])
        # Populate a real valid reaction cache before scripting query values.
        s.store('mk_react_pending',[kind+1,0]);field()
        s.store('mk_dispatch_first',[first]);s.store('mk_game_mode',[0])
        for n in ('cpu_native_unbound','cpu_native_leaf','cpu_native_moving','cpu_native_entry'):s.store(n,[0])
        s.store('cpu_native_move',bytes(6));s.store('cpu_native_rapid',bytes(4));s.store('cpu_native_seeded',[1]);s.store('cpu_native_hangouts',[0]);s.store('cpu_native_rng',initial_rng)
        if 'mk_difficulty' in symbols:s.store('mk_difficulty',[1])
        one('mk_idle_age',1,age);one('oldmotion',1,0);one('oldfighter',1,f);one('mk_motion',1,0)
        pose=ground[slot]['states']['0']['poses'][0]
        word('native_walk_saved',1,pose|(int(mirror)<<15));one('attack_facing',1,int(mirror))
        cpu=(s.limits()['left']+190)<<16;s.place_roots([cpu+((-distance if mirror else distance)<<16),cpu])
        for n in ('mk_command_velocity','native_velocity','object_velocity'):
            if n in symbols:s.store(n,bytes(8))
        return pose,cpu
    def normal_return():
        run('CpuEntryAttack');regs=api.command('READ_REGS')
        assert regs['regs'][22]==1,'Wait/backoff must re-enter NORMAL on this wake'
        assert raw('cpu_native_entry',1)==b'\0'
        return regs
    def corner_result(mirror,before):
        expected_rng=State.from_buffer_copy(initial_rng);data=Input(75,4,1,0,0,0,9)
        leaf=attack.native_source_attack(ctypes.byref(expected_rng),ctypes.byref(data));assert leaf in (10,11)
        assert not raw('cpu_native_unbound',1)[0] and raw('cpu_native_entry',1)==b'\0'
        assert raw('cpu_native_moving',1)==b'\x01' and raw('cpu_native_leaf',1)[0]==leaf
        assert raw('cpu_native_rng',6)==bytes(expected_rng)
        assert remain()==(64 if leaf==11 else 6400) and raw('cpu_native_move',6)[4]==int(leaf==11)
        speed=0x66666 if leaf==11 else 0x2ccc0
        assert cpu_root()==before+(-speed if mirror else speed)
        saved=struct.unpack('<HH',raw('native_walk_saved',4))[1]
        assert art[0]['frames'][saved&32767]==back.fighters[0].u32(back.fighters[0].u32(8)) and saved>>15==int(mirror)
    active=(1,) if os.environ.get('UMK3_CPU_WAIT_SMOKE') else (1,2,3,5,6,4,7,8)
    for slot,f in enumerate(active):
        heap=ctypes.create_string_buffer(stance.fighters[slot].data);g=ground[slot]['states']['0'];rate=g['rate'];period=g['length'];start=stance.fighters[slot].u32(0)
        backtrace=BackTrace();back.lib.source_backwalk(heap,ground[slot]['character'],0,100,ctypes.byref(backtrace))
        for mirror in (False,True):
            first=(slot+int(mirror))&1
            for distance in (75,76,95):
                ages=(0,1,period) if distance==76 else (0,)
                for age in ages:
                    pose,cpu=setup(slot,f,mirror,first,age,distance)
                    trace=StanceTrace();previous=start+(((age-1)//rate)+1)*4 if age else 0
                    stance.lib.source_drone_stance(heap,ground[slot]['character'],previous,100,ctypes.byref(trace))
                    for t in range(4):
                        before=begin_wake(distance,mirror);finish()
                        expected_entry=15 if distance<76 else 14
                        assert raw('cpu_native_entry',1)[0]==expected_entry and not raw('cpu_native_unbound',1)[0],(f,mirror,age,distance,t,'wait/backoff selection',raw('cpu_native_unbound',1).hex())
                        assert remain()==(64 if distance<76 else 96)-t
                        assert raw('cpu_native_rng',6)==initial_rng and raw('cpu_native_hangouts',1)==b'\0'
                        assert raw('mk_button_mode')[1]==0
                        if distance<76:
                            expected=art[slot]['frames'][pose] if not t else backtrace.poses[t]
                            delta=0x1ccc0 if mirror else -0x1ccc0
                            assert cpu_root()==before+delta,(f,t,'backoff fixed-point integration',cpu_root()-before,delta)
                        else:
                            expected=trace.poses[t+1];assert cpu_root()==before
                        assert art[slot]['frames'][picture()]==expected,(f,mirror,age,distance,t,'source picture')
                    cases.append(dict(test='scaled branch boundary, source phase, velocity and RNG',fighter=f,mirror=mirror,dispatch_first=first,distance=distance,previous_stance_age=age))
            # Run the complete source timeout for each process and fighter.
            for distance,duration in ((76,96),(75,64)):
                pose,cpu=setup(slot,f,mirror,first,0,distance);trace=StanceTrace()
                stance.lib.source_drone_stance(heap,ground[slot]['character'],0,100,ctypes.byref(trace))
                for t in range(duration):
                    # Retreat's equality boundary102 must not terminate it.
                    before=begin_wake(distance if not t or distance==76 else 102,mirror);finish()
                    assert raw('cpu_native_entry',1)[0]==(14 if distance==76 else 15) and remain()==duration-t
                    assert not raw('cpu_native_unbound',1)[0] and raw('cpu_native_rng',6)==initial_rng
                    expected=trace.poses[t+1] if distance==76 else art[slot]['frames'][pose] if not t else backtrace.poses[t]
                    assert art[slot]['frames'][picture()]==expected,(f,mirror,distance,t,'full timeout picture')
                    assert cpu_root()==before+(0 if distance==76 else 0x1ccc0 if mirror else -0x1ccc0)
                begin_wake(distance,mirror);normal_return();assert remain()==0
                finish();cases.append(dict(test='full source timeout and same-wake NORMAL return',fighter=f,mirror=mirror,distance=distance,sleeps=duration))
        # Let the actual other fighter finish its real reaction, without
        # scripting the predicate or remaining reaction age at CPU visits.
        for first in (0,1):
            mirror=bool((slot+first)&1);setup(slot,f,mirror,first,0,120)
            one('react_direction',0,int(mirror));one('attack_facing',0,1-int(mirror))
            velocity=-0x39999 if mirror else 0x39999
            for n in ('mk_command_velocity','native_velocity','mk_object_velocity'):
                if n in symbols:s.store(n,struct.pack('<i',velocity))
            length=raw('react_rule',8)[4];assert 1<length<96
            trace=StanceTrace();stance.lib.source_drone_stance(heap,ground[slot]['character'],0,100,ctypes.byref(trace))
            for t in range(length+2):
                input();run('CpuStep')
                if not raw('mk_reaction')[0]:
                    normal_return();assert t==length-1+first,(f,first,t,length,'real reaction exit visit order')
                    regs=api.command('READ_REGS');ret=int.from_bytes(api.memory('SRAM',regs['sp']+1,2),'big')
                    api.command('STEP_INTO');api.command(f'RUN_TO {ret}');api.wait()
                    saved=struct.unpack('<HH',raw('native_walk_saved',4))[1]&32767
                    assert art[slot]['frames'][saved]==trace.poses[t+1],(f,first,'clear wake must advance picture before NORMAL')
                    finish();break
                assert raw('mk_reaction')[0]==1
                finish();assert raw('cpu_native_entry',1)==b'\x0e' and not raw('cpu_native_unbound',1)[0]
                assert art[slot]['frames'][picture()]==trace.poses[t+1]
            else:raise AssertionError('Actual ground reaction did not return into NORMAL')
            cases.append(dict(test='actual ground reaction completion drives wait exit in process visit order',fighter=f,mirror=mirror,dispatch_first=first,source_reaction_fields=length,wait_exit_wake=t,initial_state_injected=True,subsequent_predicate_unscripted=True))
        print('Native reacting wait/backoff source clocks passed:',f,flush=True)
    # Transfers and clear predicates are scripted at the actual CPU visit.
    for mirror in (False,True):
      for first in (0,1):
        setup(0,1,mirror,first,0,76);begin_wake(76,mirror);finish()
        begin_wake(76,not mirror);finish()
        assert raw('cpu_native_entry',1)==b'\x0e' and raw('attack_facing')[1]==int(mirror),'Far wait must not query facing'
        begin_wake(76,not mirror,kind=2);normal_return();finish()
        cases.append(dict(test='far wait ignores facing and exits on exact nonreacting action',mirror=mirror,dispatch_first=first))
        setup(0,1,mirror,first,0,75);begin_wake(75,mirror);finish()
        begin_wake(103,mirror);normal_return();finish()
        cases.append(dict(test='backoff exits strictly above102',mirror=mirror,dispatch_first=first))
        setup(0,1,mirror,first,0,75);begin_wake(75,mirror);finish()
        before=begin_wake(75,not mirror);finish()
        assert raw('cpu_native_entry',1)==b'\x0c' and not raw('cpu_native_unbound',1)[0]
        saved=struct.unpack('<HH',raw('native_walk_saved',4))[1]
        first_back=back.fighters[0].u32(back.fighters[0].u32(8))
        assert art[0]['frames'][saved&32767]==first_back and saved>>15==int(mirror)
        assert cpu_root()==before,'Turn transfer must stop retreat before physics'
        cases.append(dict(test='backoff transfers to turn after distance query and retains current image',mirror=mirror,dispatch_first=first))
        for distance in (75,76):
            setup(0,1,mirror,first,0,distance);begin_wake(distance,mirror);finish()
            begin_wake(distance,mirror);one('mk_reaction',0,0);one('mk_action',0,1);finish()
            assert raw('cpu_native_unbound',1)==b'\xa3' and raw('cpu_native_entry',1)==b'\0'
            cases.append(dict(test='beware precedes wait predicate or retreat edge/distance',mirror=mirror,dispatch_first=first,distance=distance))
            setup(0,1,mirror,first,0,distance);begin_wake(distance,mirror);finish()
            input();s.store('mk_react_pending',[0,3]);run('mk_simulated')
            assert raw('cpu_native_entry',1)==b'\0' and raw('mk_reaction')[1]==3 and not raw('cpu_native_unbound',1)[0]
            cases.append(dict(test='incoming reaction cancels wait or retreat',mirror=mirror,dispatch_first=first,distance=distance))
        for gap in (63,64,65,-65):
            setup(0,1,mirror,first,0,75);begin_wake(75,mirror);finish()
            edge=s.limits()['right']+319 if mirror else s.limits()['left'];root=(edge+(-gap if mirror else gap))<<16
            before=begin_wake(75,mirror,cpu=root);finish()
            bound=bool(symbols.get('mk_cpu_retreat_corner_bound'))
            if abs(gap)<64 and bound:
                corner_result(mirror,before)
            elif abs(gap)<64:assert raw('cpu_native_unbound',1)==b'\xaf' and raw('cpu_native_entry',1)==b'\0'
            else:assert not raw('cpu_native_unbound',1)[0] and raw('cpu_native_entry',1)==b'\x0f' and remain()==63
            cases.append(dict(test='retreat absolute edge-distance boundary',mirror=mirror,dispatch_first=first,gap=gap,prephysics_position_injected=True,corner_handler_unbound=abs(gap)<64 and not bound,corner_source_rng_checked=abs(gap)<64 and bound))
        for round_state in (1,2,6):
          for distance in (75,76):
            setup(0,1,mirror,first,0,distance);begin_wake(distance,mirror);finish()
            s.store('mk_round_state',[round_state]);s.store('mk_round_tick',b'\0\0');s.store('mk_round_winner',[1]);one('mk_damage',0,100)
            begin_wake(distance,mirror);finish()
            assert raw('cpu_native_entry',1)[0]==(15 if distance==75 else 14) and remain()==(63 if distance==75 else 95)
            assert not raw('cpu_native_unbound',1)[0]
            if distance==75:assert art[0]['frames'][picture()]==back.fighters[0].u32(back.fighters[0].u32(8))
            else:assert picture()==ground[0]['states']['0']['poses'][1]
            cases.append(dict(test='wait/backoff clock and picture remain source-owned through winner status',mirror=mirror,dispatch_first=first,distance=distance,round_state=round_state,winner_status_injected=True))
        if symbols.get('mk_cpu_retreat_corner_bound'):
            for scenario in ('facing edge','winner before corner'):
                setup(0,1,mirror,first,0,75);begin_wake(75,mirror);finish()
                if scenario=='winner before corner':
                    s.store('mk_round_state',[2]);s.store('mk_round_tick',b'\0\0');s.store('mk_round_winner',[1]);one('mk_damage',0,100)
                edge=(s.limits()['left'] if mirror else s.limits()['right']+319) if scenario=='facing edge' else (s.limits()['right']+319 if mirror else s.limits()['left'])
                root=(edge+(63 if (scenario=='facing edge')==mirror else -63))<<16
                before=begin_wake(75,mirror,cpu=root);finish();corner_result(mirror,before)
                cases.append(dict(test='forced source corner selector preserves current picture and RNG',mirror=mirror,dispatch_first=first,scenario=scenario,prephysics_position_injected=True))
      for kind in (0,1,5,6,7,9):
        setup(0,1,mirror,int(mirror),0,76,kind=kind)
        begin_wake(76,mirror,kind=kind);finish()
        assert raw('cpu_native_entry',1)==b'\x0e' and not raw('cpu_native_unbound',1)[0],(kind,'admitted ACT_REACTING did not start wait')
        cases.append(dict(test='source-derived ground reaction action starts wait',kind=kind,mirror=mirror))
      setup(0,1,mirror,int(mirror),0,76,kind=10)
      begin_wake(76,mirror,kind=10);finish()
      assert raw('cpu_native_unbound',1)==b'\xa3' and raw('cpu_native_entry',1)==b'\0'
      cases.append(dict(test='airpunch sitting-duck action remains explicit',mirror=mirror))
    return dict(passed=True,cases=cases,full_roster=len(active)==8,production_ready=False,scope='Injected real CPU visits over eight supplied raw stance/back-walk heaps. Source C supplies setup/pictures/rates; native source control-flow tests cover query order and scaled76/102/64 thresholds. Exact fixed-point retreat, full96/64 sleeps, both directions/visit orders, clear predicate, turn, threat/corner and reaction cancellation boundaries. Query scripts pin the opponent after its visit; natural matches, complete action map and corner/defensive handlers remain unfinished.')
