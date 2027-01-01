"""Native movement's turnaround transfer and first-sleep picture ownership."""
import ctypes,json,os,struct
from native_fixture import Scene
from native_picture import asset_dir
from test_source_cpu_turn import NativeTurn,Trace
from test_source_cpu_random import State
from source_movement import WALK_Q12

def exercise(api,symbols,reset):
    NativeTurn.setUpClass()
    try:return _exercise(api,symbols,reset,NativeTurn)
    finally:NativeTurn.tearDownClass()

def _exercise(api,symbols,reset,source):
    s=Scene(api,symbols);out=asset_dir();cases=[];rng=bytes(State(1,2,3))
    art=json.loads((out/'reactions.json').read_text())['fighters'];run_art=json.loads((out/'run.json').read_text())['fighters']
    def raw(n,z=2):return s.raw(n,z)
    def one(n,i,v):a=bytearray(raw(n));a[i]=v;s.store(n,a)
    def word(n,i,v):a=list(struct.unpack('<HH',raw(n,4)));a[i]=v&65535;s.store(n,struct.pack('<HH',*a))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def input():run('mk_input_ready');s.store('mk_input_raw',bytes(4))
    def field():input();run('mk_simulated')
    def picture():return struct.unpack('<HH',raw('mk_dispatch_pose',4))[1]
    def root():return s.q16(1)+(48<<16)
    def setup(slot,f,mirror,first,leaf,wrong):
        reset(f,mirror);s.store('mk_no_repell',[255]);s.store('mk_no_combos',[1]);s.store('mk_dispatch_first',[first]);s.store('mk_game_mode',[0])
        cpu=(s.limits()['left']+300)<<16;s.place_roots([cpu+((-120 if mirror else 120)<<16),cpu]);s.face_players()
        for n in ('cpu_native_unbound','cpu_native_moving','cpu_native_entry'):s.store(n,[0])
        s.store('cpu_native_leaf',[leaf]);s.store('cpu_native_move',bytes(6));s.store('cpu_native_rapid',bytes(4));s.store('cpu_native_seeded',[1]);s.store('cpu_native_hangouts',[0]);s.store('cpu_native_rng',rng)
        one('mk_idle_age',1,0);one('mk_motion',1,0);one('oldmotion',1,0);one('oldfighter',1,f)
        face=int(mirror)^int(wrong);one('attack_facing',1,face);word('native_walk_saved',1,face<<15)
        for n in ('mk_command_velocity','native_velocity','mk_object_velocity'):
            if n in symbols:s.store(n,bytes(8))
        return cpu,face
    active=(1,) if os.environ.get('UMK3_CPU_MOVE_TURN_SMOKE') else (1,2,3,5,6,4,7,8)
    for slot,f in enumerate(active):
        heap=ctypes.create_string_buffer(source.fighters[slot].data)
        for mirror in (False,True):
            orders=(0,1) if slot==0 else ((slot+int(mirror))&1,)
            for first in orders:
              for leaf,initial_wrong,cross in ((11,True,False),(10,False,True),(11,False,True),(10,True,False)):
                before,oldface=setup(slot,f,mirror,first,leaf,initial_wrong);field()
                if leaf==10 and initial_wrong:
                    # d_stalk_a11 faces immediately, without the turn script.
                    assert not raw('cpu_native_unbound',1)[0] and raw('cpu_native_entry',1)==b'\0' and raw('cpu_native_moving',1)==b'\x01'
                    assert raw('attack_facing')[1]==int(mirror) and raw('mk_dispatch_face')[1]==int(mirror)
                    assert picture()==0 and raw('mk_walk_tick')[1]==0
                    assert root()==before+((-1 if mirror else 1)*WALK_Q12[slot]<<4)
                    cases.append(dict(test='walk setup faces immediately and retains flipped current image',fighter=f,mirror=mirror,dispatch_first=first))
                    continue
                retained=0
                if cross:
                    assert raw('cpu_native_entry',1)==b'\0' and raw('cpu_native_moving',1)==b'\x01'
                    input();run('CpuStep');cpu=root();s.place_roots([cpu+((120 if mirror else -120)<<16),cpu]);run('mk_simulated')
                    retained=run_art[slot]['frames'][0] if leaf==11 else art[slot]['frames'].index(source.fighters[slot].u32(source.fighters[slot].u32(4)))
                    assert root()==cpu,'Turn transfer must stop before this wake integrates motion'
                else:assert root()==before,'Run setup facing test transfers before its first physics step'
                assert raw('cpu_native_entry',1)==b'\x0c' and not raw('cpu_native_unbound',1)[0]
                assert not raw('cpu_native_moving',1)[0] and not raw('mk_running')[1] and raw('cpu_native_leaf',1)==b'\0'
                assert raw('cpu_native_move',6)[5]==0 and raw('cpu_native_rng',6)==rng
                saved=struct.unpack('<HH',raw('native_walk_saved',4))[1]
                assert saved==(retained|(oldface<<15)),(f,mirror,leaf,cross,'retained source object picture',saved,retained,oldface)
                assert picture()==retained and raw('mk_dispatch_face')[1]==oldface
                trace=Trace();source.lib.source_turn(heap,oldface,0,0,ctypes.byref(trace))
                for t in range(1,5):
                    field();assert raw('cpu_native_entry',1)==b'\x0c' and not raw('cpu_native_unbound',1)[0]
                    assert art[slot]['frames'][picture()]==trace.poses[t] and raw('attack_facing')[1]==oldface
                    assert raw('cpu_native_rng',6)==rng
                input();run('CpuEntryAttack');regs=api.command('READ_REGS')
                assert regs['regs'][22]==1 and art[slot]['frames'][picture()]==trace.pose
                assert raw('mk_dispatch_face')[1]==trace.face and raw('attack_facing')[1]==trace.face and raw('cpu_native_rng',6)==rng
                run('mk_simulated')
                cases.append(dict(test='native move transfers to source five-field turn and same-wake NORMAL',fighter=f,mirror=mirror,dispatch_first=first,leaf=leaf,initially_wrong_facing=initial_wrong,crossed_after_first_sleep=cross,retained_picture=retained,turn_return_field=5))
        print('Native movement-turn handoff passed:',f,flush=True)
    return dict(passed=True,cases=cases,full_roster=len(active)==8,production_ready=False,scope='Injected native walk/run process entries over all eight supplied heaps. Immediate walk-facing setup, pre-sleep run-facing test, after-animation crossing transfer, exact retained image/facing and stopped fractional motion, both directions and both visit orders (all Kano combinations, alternating others), original five-field turn/flip and same-wake NORMAL. Broader threat/winner/arrival and natural-match behavior remain separate.')
