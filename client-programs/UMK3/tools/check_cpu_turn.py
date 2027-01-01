"""Linked native turnaround pictures/wakes, threats and same-wake re-entry."""
import ctypes,json,os,struct
from native_fixture import Scene
from native_picture import asset_dir
from test_source_cpu_turn import NativeTurn,Trace
from test_source_cpu_attack import NativeAttack,Input
from test_source_cpu_random import State

def exercise(api,symbols,reset):
    NativeTurn.setUpClass();NativeAttack.setUpClass()
    try:return _exercise(api,symbols,reset,NativeTurn,NativeAttack.lib)
    finally:NativeAttack.tearDownClass();NativeTurn.tearDownClass()

def _exercise(api,symbols,reset,source,attack):
    s=Scene(api,symbols);cases=[];out=asset_dir();meta=json.loads((out/'reactions.json').read_text())['fighters'];ground=json.loads((out/'ground.json').read_text())['fighters']
    def raw(n,size=2):return s.raw(n,size)
    def one(n,p,v):a=bytearray(raw(n));a[p]=v;s.store(n,a)
    def word(n,p,v):a=list(struct.unpack('<HH',raw(n,4)));a[p]=v&65535;s.store(n,struct.pack('<HH',*a))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def input():run('mk_input_ready');s.store('mk_input_raw',bytes(4))
    def field():input();run('mk_simulated')
    def picture():return struct.unpack('<HH',raw('mk_dispatch_pose',4))[1]
    def setup(slot,f,mirror,first):
        reset(f,mirror);s.store('mk_no_repell',[255]);s.store('mk_no_combos',[1]);s.store('mk_dispatch_first',[first])
        cpu=s.limits()['left']+190;s.place_roots([(cpu+(-120 if mirror else 120))<<16,cpu<<16]);s.face_players()
        oldface=int(mirror)^1;pose=0
        word('native_walk_saved',1,pose|(oldface<<15));one('attack_facing',1,oldface);one('mk_idle_age',1,0)
        for n in ('cpu_native_unbound','cpu_native_leaf','cpu_native_moving','cpu_native_entry'):s.store(n,[0])
        s.store('cpu_native_move',bytes(6));s.store('cpu_native_rapid',bytes(4));s.store('cpu_native_seeded',[1]);s.store('cpu_native_hangouts',[0]);s.store('cpu_native_rng',bytes(State(1,2,3)));s.store('mk_game_mode',[0])
        return cpu,pose,oldface
    active=(1,) if os.environ.get('UMK3_CPU_TURN_SMOKE') else (1,2,3,5,6,4,7,8)
    for slot,f in enumerate(active):
      heap=ctypes.create_string_buffer(source.fighters[slot].data)
      for mirror in (False,True):
       for first in (0,1):
        for crossed in (False,True):
            cpu,initial,oldface=setup(slot,f,mirror,first);trace=Trace();source.lib.source_turn(heap,oldface,0,0,ctypes.byref(trace))
            for t in range(5):
                if crossed and t==3:s.place_roots([(cpu+(120 if mirror else -120))<<16,cpu<<16])
                field()
                assert raw('cpu_native_unbound',1)==b'\0' and raw('cpu_native_entry',1)==b'\x0c',(f,mirror,first,crossed,t,'turn must own the five source sleeps',list(raw('cpu_native_unbound',1)))
                assert meta[slot]['frames'][picture()]==(meta[slot]['frames'][initial] if not t else trace.poses[t]),(f,mirror,first,crossed,t,'turn picture',picture(),trace.poses[t])
                assert raw('mk_dispatch_face')[1]==oldface and raw('attack_facing')[1]==oldface
                assert (raw('mk_stance')[1],raw('mk_movement_step')[1])==((8,t) if t else (0,0))
                assert raw('cpu_native_rng',6)==bytes(State(1,2,3)) and raw('mk_button_mode')[1]==0
            input();run('CpuEntryAttack');regs=api.command('READ_REGS');assert regs['regs'][22]==1,'turn must re-enter NORMAL on wake5'
            assert picture()==ground[slot]['states']['8']['poses'][4]&32767 and meta[slot]['frames'][picture()]==trace.pose,'same-wake height query retained B instead of final A'
            assert raw('mk_dispatch_face')[1]==trace.face and raw('attack_facing')[1]==trace.face
            pointer=regs['regs'][24]|regs['regs'][25]<<8;return_pc=int.from_bytes(api.memory('SRAM',regs['sp']+1,2),'big')
            api.command('STEP_INTO');api.command(f'RUN_TO {return_pc}');api.wait();selected=api.command('READ_REGS')['regs'][24]
            assert not raw('cpu_native_unbound',1)[0]
            if crossed:
                assert raw('cpu_native_entry',1)==b'\x0c' and selected==0,'cross-back must start another turn on the same wake'
                assert struct.unpack('<HH',raw('native_walk_saved',4))[1]==((ground[slot]['states']['8']['poses'][4]&32767)|(trace.face<<15))
            else:
                height=3+meta[slot]['ground']-meta[slot]['bounds'][picture()][1]
                assert height>=87,'fixture expects a tall final turn picture'
                actual=Input.from_buffer_copy(api.memory('SRAM',pointer,8));expected_rng=State(1,2,3)
                assert (actual.distance,actual.difficulty,actual.cornered,actual.opponent_airborne,actual.towards,actual.kano_charging,actual.clock_tens)==(120,4,0,0,0,0,9),bytes(actual)
                expected=attack.native_source_attack(ctypes.byref(expected_rng),ctypes.byref(actual));assert selected==expected and raw('cpu_native_rng',6)==bytes(expected_rng)
                assert raw('cpu_native_entry',1)==b'\0'
            run('mk_simulated')
            cases.append(dict(test='source turn and same-wake continuation',fighter=f,mirror=mirror,dispatch_first=first,crossed_back=crossed,return_field=5,beware_fields=list(trace.checks),final_picture_refreshed=True,rng_matches=True))
       first=(slot+int(mirror))&1
       for wake in range(1,6):
            setup(slot,f,mirror,first)
            for t in range(wake):field();assert not raw('cpu_native_unbound',1)[0]
            previous=picture();input();run('CpuStep')
            one('mk_action',0,1);one('mk_strike_kind',0,0);one('mk_action_tick',0,0)
            run('CpuUnbound');regs=api.command('READ_REGS');assert regs['regs'][24]==0xa3
            assert picture()==previous and raw('mk_movement_step')[1]==wake-1,'animation advanced before beware'
            assert raw('cpu_native_rng',6)==bytes(State(1,2,3));run('mk_simulated')
            assert raw('cpu_native_entry',1)==b'\0' and raw('cpu_native_unbound',1)==b'\xa3'
            cases.append(dict(test='turn beware before every animation wake',fighter=f,mirror=mirror,dispatch_first=first,wake=wake))
       for win in (1,3,4):
            setup(slot,f,mirror,first)
            for t in range(5):
                if t==win:s.store('mk_round_state',[1]);s.store('mk_round_tick',[0,0]);s.store('mk_round_winner',[1]);one('mk_damage',0,100)
                field();assert raw('cpu_native_entry',1)==b'\x0c' and raw('mk_movement_step')[1]==t
                if t:assert meta[slot]['frames'][picture()]==trace.poses[t]
            input();run('CpuEntryAttack');regs=api.command('READ_REGS');assert regs['regs'][22]==1 and meta[slot]['frames'][picture()]==trace.pose
            run('mk_simulated');assert raw('cpu_native_unbound',1)==b'\xa2' and raw('cpu_native_entry',1)==b'\0'
            cases.append(dict(test='turn clock survives winner status',fighter=f,mirror=mirror,dispatch_first=first,winner_set_field=win,return_field=5))
      print('Native turn source wakes passed:',f,flush=True)
    for mirror in (False,True):
     for first in (0,1):
      for cancel in range(1,5):
        setup(0,1,mirror,first)
        for _ in range(cancel):field()
        s.store('mk_react_pending',[0,3]);field()
        assert raw('cpu_native_entry',1)==b'\0' and raw('mk_reaction')[1]==3 and not raw('cpu_native_unbound',1)[0]
        assert raw('cpu_native_rng',6)==bytes(State(1,2,3))
        cases.append(dict(test='incoming reaction cancels turn',fighter=1,mirror=mirror,dispatch_first=first,field=cancel))
    return dict(passed=True,cases=cases,full_roster=len(active)==8,production_ready=False,scope='Injected entry turns over supplied eight-fighter raw heaps; every picture/facing/wake and final current-picture refresh, same-wake decision or cross-back restart, beware ordering, winner-status sleeps and incoming-reaction cancellation. Original C supplies the clock; other AI turn entry points and natural matches remain separate.')
