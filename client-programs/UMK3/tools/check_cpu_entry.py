"""Real-ROM entry control flow and RNG against executed original C.

The classifier currently admits neutral states and ground punch reactions.
Yielding entry processes and other threat classes remain explicit handoffs.
"""
import ctypes,json,os,struct
from native_fixture import Scene
from native_picture import asset_dir
from test_source_cpu_entry import NativeEntry
from test_source_cpu_attack import NativeAttack,Input
from test_source_cpu_random import State

def exercise(api,symbols,reset):
    NativeEntry.setUpClass();NativeAttack.setUpClass()
    try:return _exercise(api,symbols,reset,NativeEntry.lib,NativeAttack.lib)
    finally:NativeAttack.tearDownClass();NativeEntry.tearDownClass()

def _exercise(api,symbols,reset,entry,attack):
    s=Scene(api,symbols);cases=[];meta=json.loads((asset_dir()/'reactions.json').read_text())['fighters']
    punches=json.loads((asset_dir()/'punches.json').read_text())['fighters']
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def raw(n,size=2):return s.raw(n,size)
    def one(n,p,v):a=bytearray(raw(n));a[p]=v;s.store(n,a)
    def word(n,p,v):a=list(struct.unpack('<HH',raw(n,4)));a[p]=v&65535;s.store(n,struct.pack('<HH',*a))
    special=None
    for n in range(1,1024):
        state=State(n,2,3)
        if entry.source_hangout_check(ctypes.byref(state),4,2):special=(n,2,3);break
    assert special
    profiles=(0,1,2)
    fighters=(1,) if os.environ.get('UMK3_CPU_ENTRY_SMOKE') else (1,2,3,5,6,4,7,8)
    scenarios=('fresh','rapid return','hangout','no hangouts left','turn','short','threat','punched',
               'threat before turn and short','turn before short','short before hangout','winner before threat')
    for slot,f in enumerate(fighters):
      for mirror in (False,True):
       for scenario in scenarios:
        profile=profiles[(slot+scenarios.index(scenario))%3]
        if 'hangout' in scenario:profile=1
        if 'mk_difficulty' not in symbols:profile=1
        reset(f,mirror);s.store('mk_no_repell',[255]);s.store('mk_no_combos',[1]);s.store('mk_dispatch_first',[0])
        if 'mk_difficulty' in symbols:s.store('mk_difficulty',[profile])
        cpu=s.limits()['left']+190;other=cpu+(-120 if mirror else 120);s.place_roots([other<<16,cpu<<16]);s.face_players()
        for name in ('cpu_native_unbound','cpu_native_leaf','cpu_native_moving','cpu_native_entry'):s.store(name,[0])
        s.store('cpu_native_move',bytes(6));s.store('cpu_native_rapid',bytes(4));s.store('cpu_native_seeded',[1]);s.store('cpu_native_hangouts',[0 if scenario=='no hangouts left' else 2]);s.store('mk_game_mode',[0])
        initial=special if scenario in ('hangout','short before hangout') else (1,2,3);s.store('cpu_native_rng',bytes(State(*initial)))
        pose=0;face=int(mirror)
        if 'turn' in scenario and scenario!='rapid return':face^=1
        if 'short' in scenario:
            candidates=[i for i,b in enumerate(meta[slot]['bounds']) if 3+meta[slot]['ground']-b[1]<87]
            assert candidates;pose=candidates[0]
        word('native_walk_saved',1,pose|(face<<15));one('attack_facing',1,face);one('mk_idle_age',1,0)
        if scenario=='rapid return':
            low=slot&1;s.store('cpu_native_rapid',bytes([3,7,low,5]));one('mk_action',1,1);one('mk_strike_kind',1,low);one('mk_punch_variant',1,low);one('mk_action_tick',1,0)
            pose=punches[slot]['programs'][low]['frames'][16]
        if 'threat' in scenario:one('mk_action',0,1);one('mk_strike_kind',0,0);one('mk_action_tick',0,0)
        if scenario=='punched':s.store('mk_react_pending',[3,0])
        run('mk_input_ready');s.store('mk_input_raw',bytes(4));run('CpuEntryAttack')
        regs=api.command('READ_REGS');pointer=regs['regs'][24]|regs['regs'][25]<<8
        return_pc=int.from_bytes(api.memory('SRAM',regs['sp']+1,2),'big')
        if scenario=='winner before threat':s.store('mk_round_state',[5]);s.store('mk_round_winner',[1]);one('mk_damage',0,100)
        api.command('STEP_INTO');api.command(f'RUN_TO {return_pc}');api.wait()
        selected=api.command('READ_REGS')['regs'][24];unbound=raw('cpu_native_unbound',1)[0]
        # The retained picture supplies the strict own-height query; stance
        # cursor setup must not replace it with stance image zero first.
        retained=struct.unpack('<HH',raw('native_walk_saved',4))[1]&32767
        assert retained==pose,(f,mirror,scenario,'entry replaced retained object picture',retained,pose)
        height=3+meta[slot]['ground']-meta[slot]['bounds'][pose][1]
        short=height<87;expected_rng=State(*initial);flags=4
        expected_unbound=0;expected_selected=0;probability_ran=False;backup_requested=False;turn_requested=False;hangout_requested=False
        if scenario=='winner before threat':flags|=1;expected_unbound=0xa2
        elif 'threat' in scenario:flags|=2;expected_unbound=0xa3
        elif 'turn' in scenario and scenario!='rapid return':flags&=~4;turn_requested=True
        elif short:flags|=16|128;backup_requested=True
        else:
            diff=(2,4,7)[profile];remaining=0 if scenario=='no hangouts left' else 2
            chosen=entry.source_hangout_check(ctypes.byref(expected_rng),diff,remaining)
            probability_ran=diff<=4 and bool(remaining)
            if chosen:
                flags|=32
                if 'CpuHangoutLoop' in symbols:
                    hangout_requested=True
                    duration=entry.source_hangout_duration(ctypes.byref(expected_rng),remaining)
                else:expected_unbound=0xad
            else:
                actual=Input.from_buffer_copy(api.memory('SRAM',pointer,8))
                assert (actual.distance,actual.difficulty,actual.cornered,actual.opponent_airborne,actual.towards,actual.kano_charging,actual.clock_tens)==(120,diff,0,0,0,0,9),bytes(actual)
                expected_selected=attack.native_source_attack(ctypes.byref(expected_rng),ctypes.byref(actual))
        trace=(ctypes.c_uint8*32)();n=entry.source_entry(flags,trace)
        assert (selected,unbound,raw('cpu_native_rng',6))==(expected_selected,expected_unbound,bytes(expected_rng)),(f,mirror,scenario,selected,unbound,expected_selected,expected_unbound,raw('cpu_native_rng',6).hex(),bytes(expected_rng).hex())
        assert raw('mk_button_mode')[1]==0 and raw('mk_no_block')[1]==0 and raw('mk_unthrowable')[1]==0
        assert raw('cpu_native_entry',1)[0]==(8 if backup_requested else 12 if turn_requested else 13 if hangout_requested else 0)
        if hangout_requested:
            assert raw('cpu_native_hangouts',1)[0]==remaining-1
            assert int.from_bytes(raw('cpu_native_move',2),'little')==duration
        run('mk_simulated')
        cases.append(dict(test='source entry dispatch/RNG at real function return',fighter=f,mirror=mirror,scenario=scenario,profile=profile,retained_picture=pose,native_height=height,short=short,source_events=list(trace)[:n],source_selected=expected_selected,explicit_unbound=expected_unbound,hangout_probability_ran=probability_ran,rng_matches=True,injected_state=True))
      print('Native entry dispatch passed:',f,flush=True)
    return dict(passed=True,cases=cases,production_ready=False,full_roster=len(fighters)==8,difficulty_override_available='mk_difficulty' in symbols,scope=f'{len(cases)} injected entry calls over {len(fighters)} fighters and both directions, fresh/final rapid wakes, retained short pictures, ordered winner/threat/facing/short handoffs and ground punch reactions at the ROM available difficulty. Executed original C supplies order/hangout RNG and attack choice. Full live threat classification, turn/hangout/wait processes and natural AI matches remain incomplete; backup field behavior has a separate gate.')
