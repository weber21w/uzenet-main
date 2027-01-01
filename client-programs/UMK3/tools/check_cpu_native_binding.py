"""Actual game-ROM native movement binding against an idle opponent.

Process kind is injected to exercise each event binding; movement, field
advancement, animation, stamina and interruption execute inside the game.
This diagnostic prototype deliberately stops at unsupported source processes.
"""
import json,struct,os,ctypes
from test_source_cpu_arrival import NativeArrival,Input,State
from native_fixture import Scene
from native_picture import asset_dir
from source_native_cpu_run import plan,advance,source_word

def exercise(api,symbols,reset):
    NativeArrival.setUpClass()
    try:return _exercise(api,symbols,reset,NativeArrival.lib)
    finally:NativeArrival.tearDownClass()

def _exercise(api,symbols,reset,oracle):
    s=Scene(api,symbols);cases=[];metadata=json.loads((asset_dir()/'movement.json').read_text())
    reactions=json.loads((asset_dir()/'reactions.json').read_text())['fighters']
    run_data=json.loads((asset_dir()/'run.json').read_text())
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def val(n):return s.raw(n,1)[0]
    def field(pad0=0):run('mk_input_ready');s.store('mk_input_raw',struct.pack('<HH',pad0,0));run('mk_simulated')
    def move():return struct.unpack('<HHBB',s.raw('cpu_native_move',6))
    if os.environ.get('UMK3_NATIVE_BINDING_FOCUS')=='ordinary':
      import sys
      from pathlib import Path
      sys.path.append(str(Path(__file__).resolve().parents[5]/'tools'))
      from test_source_cpu_ordinary import OrdinaryDispatch
      OrdinaryDispatch.setUpClass()
      try:
       for slot,fighter in enumerate((1,2,3,5,6,4,7,8)):
        for mirror in (False,True):
         for height in (86,87):
          for opponent_duck in (False,True):
            reset(fighter,mirror);s.write('mk_no_repell',[255]);r=s.limits();left=r['left']
            cpu=left+160;other=cpu+(-120 if mirror else 120)
            s.place_roots([other<<16,cpu<<16]);s.face_players();s.write('mk_dispatch_first',[1]);s.write('mk_idle_age',[0,0])
            saved=struct.unpack('<HH',s.raw('native_walk_saved',4));s.store('native_walk_saved',struct.pack('<HH',saved[0],32768 if mirror else 0))
            if opponent_duck:
                s.write('mk_stance',[1,0]);s.write('mk_movement_step',[6,0]);s.write('mk_movement_done',[2,0]);s.write('mk_button_mode',[2,1])
            for name in ('cpu_native_unbound','cpu_native_moving'):s.store(name,[0])
            s.store('cpu_native_move',bytes(6));s.store('cpu_native_seeded',[1]);s.store('cpu_native_rng',struct.pack('<HHH',1,2,3));s.store('cpu_native_leaf',[1]);s.store('mk_game_mode',[0])
            run('mk_input_ready');s.store('mk_input_raw',bytes(4));run('CpuStep')
            f=reactions[slot];natural_height=3+f['ground']-f['bounds'][0][1]
            edge=bytearray(s.raw('react_edge',2));edge[1]|=32;s.store('react_edge',edge)
            s.store('mk_prop_y',struct.pack('<hh',0,natural_height-height))
            expected=OrdinaryDispatch.lib.native_ordinary(1,0,int(height<87),0)
            run('mk_simulated');kind=s.raw('mk_strike_kind',2)[1]
            assert kind==(8 if expected==1 else 9),(fighter,mirror,height,opponent_duck,'source current-actor elbow/knee query',kind,expected)
            assert not val('cpu_native_unbound') and s.raw('mk_action',2)[1]==(1 if expected==1 else 2)
            assert s.raw('cpu_native_rng',6)==struct.pack('<HHH',1,2,3)
            cases.append(dict(test='source elbow uses current actor native height',fighter=fighter,mirror=mirror,height=height,opponent_duck=opponent_duck,primitive=expected,source_matches=True,synthetic_root_height=True))
         for leaf in (1,2,3):
            reset(fighter,mirror);s.write('mk_no_repell',[255]);left=s.limits()['left'];cpu=left+160;other=cpu+(-120 if mirror else 120)
            s.place_roots([other<<16,cpu<<16]);s.face_players();s.write('mk_dispatch_first',[1])
            s.write('mk_native_jump',[1,0]);s.write('mk_jump_fields',[40,0]);s.write('mk_movement_step',[5,0]);s.write('mk_native_y',[216,0]);s.write('mk_stance',[4,0])
            for name in ('cpu_native_unbound','cpu_native_moving'):s.store(name,[0])
            s.store('cpu_native_move',bytes(6));s.store('cpu_native_seeded',[1]);s.store('cpu_native_leaf',[leaf]);s.store('mk_game_mode',[0]);field()
            expected=OrdinaryDispatch.lib.native_ordinary(leaf,1,0,0)
            assert not val('cpu_native_unbound') and s.raw('mk_action',2)[1]==1
            assert list(s.raw('cpu_native_rapid',4))==[1,7,int(expected==7),0],(fighter,mirror,leaf,'source rapid-punch redirect',expected)
            assert expected==(21 if leaf==3 else 7)
            cases.append(dict(test='source airborne ordinary redirect',fighter=fighter,mirror=mirror,entry=leaf,source_selected=expected,injected_airborne_snapshot=True))
        print('Native ordinary dispatch passed:',fighter,flush=True)
      finally:OrdinaryDispatch.tearDownClass()
      return dict(passed=True,cases=cases,production_ready=False,scope='64 injected height86/87 elbow/knee cases with independent opponent stance, all eight supported fighters/both directions, plus48 airborne first-primitive redirects. Original extracted C chooses each result; rapid-punch field traces have a separate gate; later scans/recovery and natural AI matches are not proved here.')
    if os.environ.get('UMK3_NATIVE_BINDING_FOCUS')=='program-entry':
      vm='umk3_cpu_program.constprop.0';assert vm in symbols
      for fighter in (1,2,3,5,6,4,7,8):
       for mirror in (False,True):
        reset(fighter,mirror);s.write('mk_no_repell',[255]);r=s.limits()
        cpu=r['right']+319-116 if mirror else r['left']+116
        opponent=cpu+(-192 if mirror else 192)
        s.place_roots([opponent<<16,cpu<<16]);s.face_players()
        # A valid airborne process snapshot; CPU visits before its opponent.
        s.write('mk_native_jump',[1,0]);s.write('mk_jump_fields',[40,0]);s.write('mk_movement_step',[5,0]);s.write('mk_native_y',[216,0]);s.write('mk_stance',[4,0]);s.write('mk_dispatch_first',[1])
        for name in ('cpu_native_unbound','cpu_native_moving','cpu_native_leaf'):s.store(name,[0])
        s.store('cpu_native_move',bytes(6));s.store('cpu_native_seeded',[1]);s.store('cpu_native_rng',struct.pack('<HHH',3,51,111));s.store('mk_game_mode',[0])
        run('mk_input_ready');s.store('mk_input_raw',bytes(4));run(vm)
        regs=api.command('READ_REGS');address=regs['regs'][24]|regs['regs'][25]<<8
        snapshot=Input.from_buffer_copy(api.memory('SRAM',address,8))
        assert (snapshot.distance,snapshot.difficulty,snapshot.cornered,snapshot.opponent_airborne,snapshot.towards,snapshot.kano_charging)==(192,4,0,1,0,0),bytes(snapshot)
        assert snapshot.clock_tens>3
        expected_state=State(3,51,111);expected=oracle.native_source_attack(ctypes.byref(expected_state),ctypes.byref(snapshot))
        assert expected==14  #39 bytes of decision-data reads, highest observed path.
        return_pc=int.from_bytes(api.memory('SRAM',regs['sp']+1,2),'big')
        api.command('STEP_INTO');api.command(f'RUN_TO {return_pc}');api.wait()
        actual=api.command('READ_REGS')['regs'];assert actual[24]==expected and actual[1]==0
        assert s.raw('cpu_native_rng',6)==bytes(expected_state)
        run('mk_simulated');assert val('cpu_native_unbound')==expected
        cases.append(dict(test='native top-level decision with maximum observed SPI-read path',fighter=fighter,mirror=mirror,distance=192,source_selected=expected,rng_matches=True,expected_spi_bytes=39,injected_airborne_snapshot=True))
      return dict(passed=True,cases=cases,production_ready=False,scope='16 actual first-decision calls in the real ROM, all supported fighters and both directions, taking the39-byte SPI-data path. Validates source result/RNG before leaf binding and field completion without audio starvation or stack damage; airborne state/seed and roots are injected, and classifiers/forward-flip remain separate fidelity work.')
    if os.environ.get('UMK3_NATIVE_BINDING_FOCUS')=='transfer':
      for first in (0,1):
        reset(1);s.write('mk_no_repell',[255]);left=s.limits()['left']
        s.place_roots([(left+190)<<16,(left+70)<<16]);s.face_players()
        for name in ('cpu_native_unbound','cpu_native_moving'):s.store(name,[0])
        s.store('cpu_native_move',bytes(6));s.store('cpu_native_seeded',[1]);s.store('cpu_native_leaf',[1]);s.store('mk_game_mode',[0]);s.write('mk_dispatch_first',[first])
        s.write('mk_react_pending',[0,1]);field()
        assert s.raw('mk_react_pending',2)[1]==0
        assert s.raw('mk_reaction',2)[1]==1 and s.raw('mk_action',2)[1]==3,'AI startup erased pending reaction'
        assert not val('cpu_native_moving') and val('cpu_native_leaf')==0
        cases.append(dict(test='pending reaction owns CPU visit before queued elbow',dispatch_first=first,reaction=1))
      return dict(passed=True,cases=cases,production_ready=False,scope='Two injected fast-transfer handoffs in the same84-case-tested program; verifies pending hit reaction survives native AI entry in either dispatch order, not full combat parity.')
    for slot,fighter in enumerate((1,2,3,5,6,4,7,8)):
      for mirror in (False,True):
       for kind in (10,11,4,8):
        reset(fighter,mirror);s.write('mk_no_repell',[255])
        left=s.limits()['left'];roots=[left+70,left+190] if mirror else [left+190,left+70]
        s.place_roots([p<<16 for p in roots]);s.face_players()
        for name in ('cpu_native_unbound','cpu_native_moving'):s.store(name,[0])
        s.store('cpu_native_move',bytes(6));s.store('cpu_native_seeded',[1]);s.store('cpu_native_rng',struct.pack('<HHH',1,2,3));s.store('cpu_native_leaf',[kind]);s.store('mk_game_mode',[0])
        before=s.q16(1);field();after=s.q16(1)
        speed=0x66666 if kind==11 else metadata['walk_velocity'][slot]
        sign=-1 if mirror else 1
        assert after-before==sign*speed,(fighter,mirror,kind,'entry velocity',after-before,sign*speed)
        expected=6400 if kind==10 else 48 if kind==8 else 64
        assert move()==(expected,59 if kind==8 else 51,int(kind==11),5),(fighter,mirror,kind,move())
        assert not val('cpu_native_unbound')
        for tick in range(1,4):
            before=s.q16(1);field();assert s.q16(1)-before==sign*speed
            assert move()[0]==expected-tick and move()[3]==5,(fighter,kind,tick,move())
            if kind==11:assert s.raw('mk_stamina',2)[1]==48-tick
        # Strict less-than check: equality must still sleep and decrement.
        threshold=move()[1];cpu=s.q16(1);s.place_roots([cpu+sign*(threshold<<16),cpu]);field()
        assert not val('cpu_native_unbound') and move()[0]==expected-4
        # A near placement is observed after sleep and before another step.
        cpu=s.q16(1);s.place_roots([cpu+sign*((threshold-1)<<16),cpu])
        initial=State.from_buffer_copy(s.raw('cpu_native_rng',6))
        difficulty=(2,4,7)[val('mk_difficulty')] if 'mk_difficulty' in symbols else 4
        source_input=Input(threshold-1,difficulty,0,0,0,0,val('mk_timer')//10)
        height=None;short_query=0
        if kind==11:
            picture=source_word(run_data['fighters'][slot],5)&0x7fff
            f=reactions[slot];height=3+f['ground']-f['bounds'][picture][1];short_query=int(height<87)
        selected=oracle.native_source_arrive(ctypes.byref(initial),ctypes.byref(source_input),kind,expected-4,short_query)
        field()
        assert s.raw('cpu_native_rng',6)==bytes(initial),(fighter,kind,'arrival RNG order')
        assert not val('cpu_native_moving')
        if selected==2:
            assert not val('cpu_native_unbound') and s.raw('mk_action',2)[1]==2 and s.raw('mk_strike_kind',2)[1]==9,(fighter,kind,'immediate native knee')
        elif selected in (7,21):
            assert not val('cpu_native_unbound') and list(s.raw('cpu_native_rapid',4))==[1,7,int(selected==7),0]
        else:
            assert val('cpu_native_unbound')==selected,(fighter,kind,'native parent follow-up',val('cpu_native_unbound'),selected)
        assert int.from_bytes(s.raw('mk_command_velocity',8)[4:8],'little',signed=True)==0
        cases.append(dict(fighter=fighter,mirror=mirror,kind=kind,entry_velocity=sign*speed,first_sleep_no_decrement=True,equality_slept=True,arrival_stopped=True,native_parent_selected=selected,short_query_height=height,arrival_rng_matches_source=True))
      print('Native game-ROM movement binding passed:',fighter,flush=True)
    # Height-query contract, not natural Run posture: at the CPU process
    # entry, inject a root-height override used by existing reaction geometry.
    # This distinguishes the actor being queried and strict height<87. The
    # original source parents still determine outcome and RNG consumption.
    for slot,fighter in enumerate((1,2,3,5,6,4,7,8)):
      for mirror in (False,True):
       for profile in (range(3) if 'mk_difficulty' in symbols else (1,)):
        for height in (86,87):
          reset(fighter,mirror);s.write('mk_no_repell',[255])
          if 'mk_difficulty' in symbols:s.write('mk_difficulty',[profile])
          left=s.limits()['left'];roots=[left+70,left+190] if mirror else [left+190,left+70]
          s.place_roots([p<<16 for p in roots]);s.face_players()
          for name in ('cpu_native_unbound','cpu_native_moving'):s.store(name,[0])
          s.store('cpu_native_move',bytes(6));s.store('cpu_native_seeded',[1]);s.store('cpu_native_rng',struct.pack('<HHH',1,2,3));s.store('cpu_native_leaf',[17]);s.store('mk_game_mode',[0]);field()
          cpu=s.q16(1);sign=-1 if mirror else 1;s.place_roots([cpu+sign*(50<<16),cpu])
          initial=State.from_buffer_copy(s.raw('cpu_native_rng',6));difficulty=(2,4,7)[profile]
          expected=oracle.native_source_arrive(ctypes.byref(initial),ctypes.byref(Input(50,difficulty,0,0,0,0,9)),17,64,int(height<87))
          assert expected==2
          run('mk_input_ready');s.store('mk_input_raw',bytes(4));run('CpuStep')
          picture=source_word(run_data['fighters'][slot],1)&0x7fff
          f=reactions[slot];natural_height=3+f['ground']-f['bounds'][picture][1]
          edge=bytearray(s.raw('react_edge',2));edge[1]|=32;s.store('react_edge',edge)
          s.store('mk_prop_y',struct.pack('<hh',0,natural_height-height));run('mk_simulated')
          assert s.raw('cpu_native_rng',6)==bytes(initial),(fighter,mirror,profile,height,'height query/RNG')
          assert not val('cpu_native_unbound') and s.raw('mk_action',2)[1]==2
          assert not val('cpu_native_moving') and move()[0]==64
          cases.append(dict(test='source current-actor short query boundary',fighter=fighter,mirror=mirror,profile=profile,height=height,source_selected=expected,rng_matches=True,synthetic_root_height=True))
      print('Native arrival short-height boundaries passed:',fighter,flush=True)
    # Keep native roots in range to isolate arbitrary-length animation and
    # turbo behavior; this is not a natural pursuit/match-play fixture.
    run_data=json.loads((asset_dir()/'run.json').read_text());run_plan=plan(run_data)
    for slot,fighter in enumerate((1,2,3,5,6,4,7,8)):
      for mirror in (False,True):
        reset(fighter,mirror);s.write('mk_no_repell',[255]);left=s.limits()['left']
        roots=[left+70,left+190] if mirror else [left+190,left+70]
        s.place_roots([p<<16 for p in roots]);s.face_players()
        for name in ('cpu_native_unbound','cpu_native_moving'):s.store(name,[0])
        s.store('cpu_native_move',bytes(6));s.store('cpu_native_seeded',[1]);s.store('cpu_native_leaf',[11]);s.store('mk_game_mode',[0]);field()
        s.store('cpu_native_move',struct.pack('<HHBB',1000,51,1,5));phase=0;footsteps=[]
        for age in range(1,81):
            s.place_roots([p<<16 for p in roots]);field()
            expected=source_word(run_data['fighters'][slot],age)
            actual=int.from_bytes(s.raw('native_walk_saved',4)[2:4],'little')
            phase=advance(phase,run_plan['periods'][slot],run_plan['intros'][slot])
            assert actual==expected,(fighter,mirror,age,phase,'native Run image/callback',actual,expected)
            assert s.raw('mk_run_tick',2)[1]==phase and move()[0]==1000-age
            assert not val('cpu_native_unbound') and s.raw('mk_running',2)[1]==1
            assert s.raw('mk_stamina',2)[1]==max(0,48-age),(fighter,age,'CPU run stops draining at zero')
            if actual&32768:footsteps.append(age)
        cases.append(dict(test='complete native Run loop beyond human cache and zero stamina',fighter=fighter,mirror=mirror,fields=80,footstep_fields=footsteps,extra_words=6 if slot==7 else 0))
      print('Complete native CPU Run loop passed:',fighter,flush=True)
    # A new human punch is visible to AI only if that fighter has visited.
    for first in (0,1):
        reset(1);s.write('mk_no_repell',[255]);left=s.limits()['left']
        s.place_roots([(left+190)<<16,(left+70)<<16]);s.face_players()
        for name in ('cpu_native_unbound','cpu_native_moving'):s.store(name,[0])
        s.store('cpu_native_move',bytes(6));s.store('cpu_native_seeded',[1]);s.store('cpu_native_leaf',[11]);s.store('mk_game_mode',[0]);field()
        s.write('mk_dispatch_first',[first]);remaining=move()[0];field(2)
        assert s.raw('mk_action',2)[0]==1,'physical Y did not start human high punch'
        if first==0:
            assert val('cpu_native_unbound')==0x94 and move()[0]==remaining
        else:
            assert val('cpu_native_unbound')==0 and move()[0]==remaining-1
            field();assert val('cpu_native_unbound')==0x94 and move()[0]==remaining-1
        cases.append(dict(test='AI observes new human action in owner dispatch order',dispatch_first=first))
    # A running process wakes by draining turbo before winner dispatch.
    for running in (False,True):
        reset(1);s.write('mk_no_repell',[255]);left=s.limits()['left']
        s.place_roots([(left+190)<<16,(left+70)<<16]);s.face_players()
        for name in ('cpu_native_unbound','cpu_native_moving'):s.store(name,[0])
        s.store('cpu_native_move',bytes(6));s.store('cpu_native_seeded',[1]);s.store('cpu_native_leaf',[11 if running else 10]);s.store('mk_game_mode',[0]);field()
        remaining=move()[0];before=s.raw('mk_stamina',2)[1]
        s.write('mk_round_state',[2]);s.write('mk_round_winner',[0]);field()
        assert val('cpu_native_unbound')==0x92 and move()[0]==remaining
        assert s.raw('mk_stamina',2)[1]==before-int(running)
        cases.append(dict(test='turbo before winner transfer',running=running,timeout_unchanged=True))
    return dict(passed=True,cases=cases,production_ready=False,scope='64 injected native movement entries in the real ROM, all eight fighters and both directions; field-by-field velocity/timers, run stamina, strict threshold, source-selected immediate arrival continuation and16 complete80-field Run cycles plus32 fixed-Normal synthetic root-height boundary cases,2 dispatch-order and2 winner-transfer ordering cases. No native decision-tree or full-game fidelity claim.')
