"""Real entry/arrival decisions with source-derived charge roles and ages."""
import ctypes,json,os,struct
from native_fixture import Scene
from test_source_cpu_charge import NativeCharge
from test_source_cpu_attack import NativeAttack,Input
from test_source_cpu_arrival import NativeArrival
from test_source_cpu_random import State
from source_cpu_program import program
from test_cpu_program import entry_for

def exercise(api,symbols,reset):
    NativeCharge.setUpClass();NativeAttack.setUpClass();NativeArrival.setUpClass()
    try:return _exercise(api,symbols,reset,NativeCharge.lib,NativeAttack.lib,NativeArrival.lib)
    finally:NativeArrival.tearDownClass();NativeAttack.tearDownClass();NativeCharge.tearDownClass()

def _exercise(api,symbols,reset,charge,attack,arrival):
    s=Scene(api,symbols);cases=[];_,entries,_=program();vm='umk3_cpu_program.constprop.0'
    assert vm in symbols
    def raw(n,size=2):return s.raw(n,size)
    def word(n,p=0):return struct.unpack('<HH',raw(n,4))[p]
    def one(n,p,v):a=bytearray(raw(n));a[p]=v;s.store(n,a)
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def input(p0,p1):run('mk_input_ready');s.store('mk_input_raw',struct.pack('<HH',p0,p1))
    def ready(f,mirror,other,first):
        reset(f,mirror);s.store('mk_no_repell',[255]);s.store('mk_no_combos',[1]);s.store('mk_dispatch_first',[first])
        one('mk_fighter',0,other);one('mk_roster',0,other)
        cpu=s.limits()['left']+190;s.place_roots([(cpu+(-90 if mirror else 90))<<16,cpu<<16]);s.face_players()
        # Rising disables ordinary LK while queue_and_jump still timestamps
        # its close; this isolates the predicate from an offensive counter.
        one('mk_stance',0,5);one('mk_movement_step',0,0);one('mk_movement_done',0,0);one('mk_button_mode',0,0)
        for n in ('cpu_native_unbound','cpu_native_leaf','cpu_native_moving','cpu_native_entry'):s.store(n,[0])
        s.store('cpu_native_move',bytes(6));s.store('cpu_native_rapid',bytes(4));s.store('cpu_native_seeded',[1]);s.store('cpu_native_hangouts',[0]);s.store('cpu_native_rng',bytes(State(1,2,3)));s.store('mk_game_mode',[0])
    scenarios=(('age71',71,0,256,1),('age72',72,0,256,1),('unset',None,0,256,1),
               ('other pad only',73,256,0,1),('other face button',73,0,1,1),('nonKano',73,0,256,2))
    if os.environ.get('UMK3_CPU_CHARGE_GUARD_ONLY'):
        ready(1,False,1,0);input(0,256);run('CpuStep');clock=word('mk_input_clock')
        stamp=(clock-71)&65535
        if not stamp:clock=(clock+1)&65535;s.store('mk_input_clock',struct.pack('<H',clock));stamp=(clock-71)&65535
        s.store('mk_lk_stamp',struct.pack('<HH',stamp,(clock-200)&65535));s.store('cpu_native_rng',bytes(State(1,2,3)))
        run('CpuEntryAttack');regs=api.command('READ_REGS');pointer=regs['regs'][24]|regs['regs'][25]<<8
        return_pc=int.from_bytes(api.memory('SRAM',regs['sp']+1,2),'big')
        api.command('STEP_INTO');api.command(f'RUN_TO {return_pc}');api.wait()
        actual=Input.from_buffer_copy(api.memory('SRAM',pointer,8));expected_state=State(1,2,3)
        assert actual.kano_charging==charge.original_charge(1,0,0,0,64,clock,stamp,(clock-200)&65535)==0
        expected=attack.native_source_attack(ctypes.byref(expected_state),ctypes.byref(actual))
        selected=api.command('READ_REGS')['regs'][24]
        assert selected==expected and raw('cpu_native_unbound',1)!=b'\x90' and raw('cpu_native_rng',6)==bytes(expected_state),('premature charge diagnostic stopped a valid source decision',selected,expected,list(raw('cpu_native_unbound',1)))
        run('mk_simulated')
        return dict(passed=True,cases=[dict(test='under-threshold own LK must reach source decision',age=71,source_selected=expected)],production_ready=False,full_roster=False,scope='One real entry return; original C predicate/decision and full RNG state. Used as a negative control against the prior broad diagnostic gate.')
    fighters=(1,) if os.environ.get('UMK3_CPU_CHARGE_SMOKE') else (1,2,3,5,6,4,7,8)
    for slot,f in enumerate(fighters):
      for mirror in (False,True):
       for mode in ('entry','arrival'):
        for index,(name,age,p0,p1,other) in enumerate(scenarios):
            first=(slot+index+int(mirror))&1;ready(f,mirror,other,first)
            distance=(50,90,120,240)[(slot+index)%4] if mode=='entry' else 50
            if mode=='arrival':
                s.store('cpu_native_leaf',[10]);input(0,0);run('mk_simulated')
                assert raw('cpu_native_moving',1)==b'\1'
            cpu=s.q16(1);s.place_roots([cpu+(-distance if mirror else distance)*65536,cpu])
            input(p0,p1);run('CpuStep');clock=word('mk_input_clock')
            stamp=(clock-age)&65535 if age is not None else 0
            if age is not None and not stamp:
                # Preserve the explicit threshold case rather than silently
                # turn it into the separate unset-zero sentinel case.
                clock=(clock+1)&65535;s.store('mk_input_clock',struct.pack('<H',clock));stamp=(clock-age)&65535
            effective=(clock-stamp)&65535 if stamp else 1920
            poison=(clock-(200 if effective<72 else 1))&65535
            s.store('mk_lk_stamp',struct.pack('<HH',stamp,poison));s.store('cpu_native_rng',bytes(State(1,2,3)))
            run(vm);regs=api.command('READ_REGS');pointer=regs['regs'][24]|regs['regs'][25]<<8
            actual=Input.from_buffer_copy(api.memory('SRAM',pointer,8))
            expected_charge=charge.original_charge(1,0,0 if other==1 else 4,64 if p0==256 else 0,64 if p1==256 else 128 if p1==1 else 0,clock,stamp,poison)
            assert (actual.distance,actual.difficulty,actual.cornered,actual.opponent_airborne,actual.towards,actual.kano_charging,actual.clock_tens)==(distance,4,0,0,0,expected_charge,9),(f,mirror,mode,name,bytes(actual),expected_charge)
            expected_state=State(1,2,3)
            if mode=='entry':
                assert regs['regs'][22]==entries['attack'];expected=attack.native_source_attack(ctypes.byref(expected_state),ctypes.byref(actual))
            else:
                remaining=struct.unpack('<H',raw('cpu_native_move',2))[0]
                # d_stalk_a11 breaks on distance before its do/while
                # decrement, so an in-range first wake retains6400.
                assert remaining==6400 and regs['regs'][22]==entry_for(10,entries),(remaining,regs['regs'][22],entry_for(10,entries))
                expected=arrival.native_source_arrive(ctypes.byref(expected_state),ctypes.byref(actual),10,remaining,0)
            return_pc=int.from_bytes(api.memory('SRAM',regs['sp']+1,2),'big')
            api.command('STEP_INTO');api.command(f'RUN_TO {return_pc}');api.wait()
            assert api.command('READ_REGS')['regs'][24]==expected and raw('cpu_native_rng',6)==bytes(expected_state)
            assert not raw('cpu_native_unbound',1)[0],'Charge gate stopped before source decision completed'
            run('mk_simulated')
            assert raw('cpu_native_unbound',1)!=b'\x90'
            cases.append(dict(test='source charge predicate and real decision continuation',fighter=f,opponent=other,mirror=mirror,dispatch_first=first,mode=mode,scenario=name,distance=distance,clock=clock,stamp=stamp,effective_age=effective,own_pad=p1,other_pad=p0,kano_charging=expected_charge,source_selected=expected,rng_matches=True,injected_timestamp=True))
       ready(f,mirror,1,slot&1);clock=word('mk_input_clock');s.store('mk_lk_stamp',struct.pack('<HH',(clock-200)&65535,(clock-1)&65535))
       input(256,256);run('CpuStep');clock=word('mk_input_clock');stamp=word('mk_lk_stamp')
       assert stamp==clock,'Fresh opponent LK close was not recorded before CPU process visit'
       run(vm);regs=api.command('READ_REGS');pointer=regs['regs'][24]|regs['regs'][25]<<8
       actual=Input.from_buffer_copy(api.memory('SRAM',pointer,8));expected_charge=charge.original_charge(1,0,0,64,64,clock,stamp,word('mk_lk_stamp',1))
       assert actual.kano_charging==expected_charge and (expected_charge==0 or clock==0)
       run('mk_simulated');assert raw('cpu_native_unbound',1)!=b'\x90'
       cases.append(dict(test='physical LK close timestamp precedes native decision',fighter=f,mirror=mirror,clock=clock,stamp=stamp,kano_charging=expected_charge,injected_timestamp=False))
      print('Native charge binding passed:',f,flush=True)
    return dict(passed=True,cases=cases,production_ready=False,full_roster=len(fighters)==8,scope=f'{len(cases)} linked entry/arrival decisions over {len(fighters)} CPU fighters/both directions, source actor/pad/stamp roles, threshold71/72/default and physical close ordering. Original C supplies predicate and decision/RNG oracle. Seeds/most timestamp states are injected; full shared-RNG and natural-match parity are separate.')
