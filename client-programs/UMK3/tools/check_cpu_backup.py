"""Linked d_backup_jsrp: six pictures/fields, checks, resume and fastxfer."""
import ctypes,json,os,struct
from native_fixture import Scene
from native_picture import asset_dir
from test_source_cpu_backup import NativeBackup,Trace
from test_source_cpu_attack import NativeAttack,Input
from test_source_cpu_random import State

def exercise(api,symbols,reset):
    NativeBackup.setUpClass();NativeAttack.setUpClass()
    try:return _exercise(api,symbols,reset,NativeBackup,NativeAttack.lib)
    finally:NativeAttack.tearDownClass();NativeBackup.tearDownClass()

def _exercise(api,symbols,reset,source,attack):
    s=Scene(api,symbols);cases=[];meta=json.loads((asset_dir()/'reactions.json').read_text())['fighters']
    def raw(n,size=2):return s.raw(n,size)
    def one(n,p,v):a=bytearray(raw(n));a[p]=v;s.store(n,a)
    def word(n,p,v):a=list(struct.unpack('<HH',raw(n,4)));a[p]=v&65535;s.store(n,struct.pack('<HH',*a))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def input():run('mk_input_ready');s.store('mk_input_raw',bytes(4))
    def field():input();run('mk_simulated')
    def picture():return struct.unpack('<HH',raw('mk_dispatch_pose',4))[1]
    def setup(slot,f,mirror,first):
        reset(f,mirror);s.store('mk_no_repell',[255]);s.store('mk_no_combos',[1]);s.store('mk_dispatch_first',[first])
        cpu=s.limits()['left']+190;other=cpu+(-120 if mirror else 120);s.place_roots([other<<16,cpu<<16]);s.face_players()
        candidates=[i for i,b in enumerate(meta[slot]['bounds']) if 3+meta[slot]['ground']-b[1]<87];assert candidates
        word('native_walk_saved',1,candidates[0]|(int(mirror)<<15));one('mk_idle_age',1,0)
        for n in ('cpu_native_unbound','cpu_native_leaf','cpu_native_moving','cpu_native_entry'):s.store(n,[0])
        s.store('cpu_native_move',bytes(6));s.store('cpu_native_rapid',bytes(4));s.store('cpu_native_seeded',[1]);s.store('cpu_native_hangouts',[0]);s.store('cpu_native_rng',bytes(State(1,2,3)));s.store('mk_game_mode',[0])
        return cpu
    active=(1,) if os.environ.get('UMK3_CPU_BACKUP_SMOKE') else (1,2,3,5,6,4,7,8)
    winner_only=bool(os.environ.get('UMK3_CPU_BACKUP_WIN_ONLY'))
    fighters=() if winner_only else active
    for slot,f in enumerate(fighters):
      heap=ctypes.create_string_buffer(source.fighters[slot].data)
      for mirror in (False,True):
       for first in (0,1):
        for crossed in (False,True):
            cpu=setup(slot,f,mirror,first);trace=Trace();source.lib.source_backup(heap,0,ctypes.byref(trace))
            for t in range(6):
                if crossed and t==5:
                    other=cpu+(120 if mirror else -120);s.place_roots([other<<16,cpu<<16])
                field();pose=picture()
                assert meta[slot]['frames'][pose]==trace.poses[t],(f,mirror,first,crossed,t,'backup picture',pose,trace.poses[t])
                assert raw('cpu_native_entry',1)==b'\x08' and raw('mk_stance')[1]==5 and raw('mk_movement_step')[1]==t+1
                assert not raw('cpu_native_unbound',1)[0] and raw('cpu_native_rng',6)==bytes(State(1,2,3))
                assert raw('mk_button_mode')[1]==0 and raw('mk_no_block')[1]==0
            input();run('CpuEntryAttack');regs=api.command('READ_REGS');assert regs['regs'][22]==9,'backup restarted entry instead of continuing at hangout_check'
            assert raw('cpu_native_entry',1)==b'\0' and raw('mk_stance')[1]==0
            if crossed:assert raw('attack_facing')[1]==int(mirror),'backup re-faced after its final sleep'
            pointer=regs['regs'][24]|regs['regs'][25]<<8;return_pc=int.from_bytes(api.memory('SRAM',regs['sp']+1,2),'big')
            api.command('STEP_INTO');api.command(f'RUN_TO {return_pc}');api.wait()
            selected=api.command('READ_REGS')['regs'][24];actual=Input.from_buffer_copy(api.memory('SRAM',pointer,8))
            assert (actual.distance,actual.difficulty,actual.cornered,actual.opponent_airborne,actual.towards,actual.kano_charging,actual.clock_tens)==(120,4,0,0,0,0,9),bytes(actual)
            expected_rng=State(1,2,3);expected=attack.native_source_attack(ctypes.byref(expected_rng),ctypes.byref(actual))
            assert selected==expected and raw('cpu_native_rng',6)==bytes(expected_rng)
            run('mk_simulated')
            cases.append(dict(test='six-field source backup and same-wake continuation',fighter=f,mirror=mirror,dispatch_first=first,crossed_after_last_check=crossed,source_picture_fields=6,source_beware_fields=[2,4],continuation_event=9,return_field=6,source_selected=expected,rng_matches=True,injected_short_picture=True))
       # Observe both prescribed threat wakes; earlier fields must keep sleeping.
       first=(slot+int(mirror))&1
       for handoff in (1,2):
            cpu=setup(slot,f,mirror,first);trace=Trace();source.lib.source_backup(heap,handoff,ctypes.byref(trace))
            for t in range(trace.time):
                if t==trace.time-1:one('mk_action',0,1);one('mk_strike_kind',0,0);one('mk_action_tick',0,0)
                field();assert not raw('cpu_native_unbound',1)[0]
                assert meta[slot]['frames'][picture()]==trace.poses[t]
            input();run('CpuUnbound');regs=api.command('READ_REGS');assert regs['regs'][24]==0xa3
            assert raw('mk_movement_step')[1]==trace.time and meta[slot]['frames'][picture()]==trace.poses[trace.time-1]
            assert raw('cpu_native_rng',6)==bytes(State(1,2,3))
            run('mk_simulated');assert raw('cpu_native_unbound',1)==b'\xa3' and raw('cpu_native_entry',1)==b'\0'
            cases.append(dict(test='backup source beware sleep boundary',fighter=f,mirror=mirror,dispatch_first=first,threat_injected_field=trace.time-1,handoff_field=trace.time,source_matches=True))
      print('Native backup fields passed:',f,flush=True)
    for mirror in (() if winner_only else (False,True)):
     for first in (0,1):
      for cancel in (1,2,4,5):
        setup(0,1,mirror,first)
        for _ in range(cancel):field()
        s.store('mk_react_pending',[0,3]);field()
        assert raw('cpu_native_entry',1)==b'\0' and raw('mk_reaction')[1]==3 and raw('mk_action')[1]==3
        assert not raw('cpu_native_unbound',1)[0] and raw('cpu_native_rng',6)==bytes(State(1,2,3))
        cases.append(dict(test='incoming reaction cancels backup continuation',fighter=1,mirror=mirror,dispatch_first=first,field=cancel))
    for slot,f in enumerate(active):
      heap=ctypes.create_string_buffer(source.fighters[slot].data);trace=Trace();source.lib.source_backup(heap,0,ctypes.byref(trace))
      for mirror in (False,True):
       first=(slot+int(mirror))&1
       for win in (1,3,5):
        setup(slot,f,mirror,first)
        for t in range(6):
            if t==win:
                s.store('mk_round_state',[1]);s.store('mk_round_tick',[0,0]);s.store('mk_round_winner',[1]);one('mk_damage',0,100)
            field()
            assert raw('cpu_native_entry',1)==b'\x08' and raw('mk_movement_step')[1]==t+1,(f,mirror,win,t,'CPU backup clock stopped after winner status',list(raw('mk_movement_step')))
            assert meta[slot]['frames'][picture()]==trace.poses[t],(f,mirror,win,t,'winner changed backup picture timing')
        input();run('CpuEntryAttack');regs=api.command('READ_REGS')
        assert regs['regs'][22]==9 and raw('cpu_native_entry',1)==b'\0','winner status changed backup return boundary'
        run('mk_simulated')
        cases.append(dict(test='backup clock continues through winner status',fighter=f,mirror=mirror,dispatch_first=first,winner_set_field=win,source_picture_fields=6,return_field=6,continuation_event=9,injected_winner_status=True))
      print('Native backup winner timing passed:',f,flush=True)
    return dict(passed=True,cases=cases,production_ready=False,full_roster=len(active)==8,winner_only=winner_only,scope=f'{len(cases)} linked cases over {len(active)} fighters/directions, source six-field backup with beware wakes2/4 and same-wake continuation6, including winner status changes. Full mode also covers owner order, crossing and16 fast-transfer cancellations. Original C supplies raw-heap picture/sleep oracle. Subsequent winner/reaction dispatch and natural full-match parity remain separate.')
