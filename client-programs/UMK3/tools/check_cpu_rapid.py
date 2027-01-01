"""Linked game rapid-punch binding; original C supplies per-field pictures.

Entries and repeated stationary targets are injected. This verifies the leaf,
collision/reaction bindings and interruption, not natural AI or drone_entry.
"""
import ctypes,json,struct
from native_fixture import Scene
from native_picture import asset_dir
from test_source_cpu_rapid import NativeRapid,Trace

def exercise(api,symbols,reset):
    NativeRapid.setUpClass()
    try:return _exercise(api,symbols,reset,NativeRapid)
    finally:NativeRapid.tearDownClass()

def _exercise(api,symbols,reset,source):
    s=Scene(api,symbols);cases=[]
    frames=json.loads((asset_dir()/'reactions.json').read_text())['fighters']
    def raw(n,size=2):return s.raw(n,size)
    def pair(n,p,v):a=bytearray(raw(n));a[p]=v;s.store(n,a)
    def word(n,p=0):return struct.unpack('<HH',raw(n,4))[p]
    def words(n,p,v):a=list(struct.unpack('<HH',raw(n,4)));a[p]=v&65535;s.store(n,struct.pack('<HH',*a))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(guard=False):
        run('mk_input_ready');s.store('mk_input_raw',struct.pack('<HH',2048 if guard else 0,0));run('mk_simulated')
    def prepare(f,mirror,low,first):
        reset(f,mirror);s.store('mk_no_repell',[255]);s.store('mk_no_combos',[1]);s.store('mk_dispatch_first',[first])
        cpu=s.limits()['left']+160;other=cpu+(-120 if mirror else 120)
        s.place_roots([other<<16,cpu<<16]);s.face_players()
        for n in ('cpu_native_unbound','cpu_native_moving'):s.store(n,[0])
        s.store('cpu_native_move',bytes(6));s.store('cpu_native_rapid',bytes(4))
        s.store('cpu_native_seeded',[1]);s.store('cpu_native_leaf',[7 if low else 21]);s.store('cpu_native_rng',struct.pack('<HHH',1,2,3))
        s.store('mk_game_mode',[0]);pair('mk_unthrowable',1,1)
        words('mk_jump_fraction',1,0xace1);words('mk_prop_y',1,-40)
        field()
        assert list(raw('cpu_native_rapid',4))==[1,7,low,0]
        assert raw('mk_action')[1]==1 and raw('mk_strike_kind')[1]==low
        assert raw('mk_no_block')[1] and raw('mk_button_mode')[1]==0
        assert raw('mk_unthrowable')[1]==1 and word('mk_prop_y',1)==0 and word('mk_jump_fraction',1)==0xace1
        assert raw('mk_front_player',1)==b'\1'
        assert raw('cpu_native_rng',6)==struct.pack('<HHH',1,2,3)
        return cpu
    def target(cpu,mirror,contact):
        # Deliberately restore the victim before each owner visit, so all seven
        # contacts can be verified without assuming a natural juggle/combo.
        other=cpu+((-32 if mirror else 32) if contact else (-120 if mirror else 120))
        # Assemble writes from one paused snapshot, then pipeline them. Do not
        # refetch all SRAM after every single-byte fixture update.
        commands=[]
        def store(n,v):commands.append(f'WRITE_MEM SRAM {symbols[n]&4095} '+' '.join(str(x) for x in v))
        def one(n,p,v):a=bytearray(raw(n));a[p]=v;store(n,a)
        def two(n,p,v):a=list(struct.unpack('<HH',raw(n,4)));a[p]=v&65535;store(n,struct.pack('<HH',*a))
        points=[(other-48)<<16,(cpu-48)<<16]
        store('mk_x',struct.pack('<hh',*[p>>17 for p in points]));store('position_fraction',[(p>>13)&15 for p in points]);store('mk_motion_remainder',struct.pack('<HH',*[p&8191 for p in points]))
        for n in ('mk_action','mk_reaction','mk_guard_stun','mk_stance','mk_native_jump','mk_native_y','mk_launch_height','mk_no_block','react_edge','mk_unthrowable','mk_react_pending','mk_damage_scale','mk_combo_hits','mk_react_blocks'):
            one(n,0,0)
        two('mk_prop_y',0,0);two('mk_jump_fraction',0,0);two('native_walk_saved',0,0 if mirror else 32768)
        one('mk_button_mode',0,1);one('mk_idle_age',0,0);one('oldmotion',0,255);one('mk_movement_done',0,0)
        one('mk_damage',0,0);one('mk_psx_fraction',0,83)
        store('mk_command_velocity',bytes(8));store('mk_object_velocity',bytes(8))
        for n in range(0,len(commands),8):api.commands(commands[n:n+8])
    patterns=(('miss',0,False),('one hit then miss',1,False),('two blocks then miss',3,True),('seven hits',127,False))
    for slot,f in enumerate((1,2,3,5,6,4,7,8)):
      for mirror in (False,True):
       for low in (0,1):
        for name,hits,guarded in patterns:
         first=(slot+low+int(mirror))&1;cpu=prepare(f,mirror,low,first)
         trace=Trace();heap=ctypes.create_string_buffer(source.fighters[slot].data)
         source.lib.original_rapid(heap,low,hits,ctypes.byref(trace))
         check_fields=list(trace.checks)[:trace.count];observed=[];contacts=0
         for t in range(trace.time):
            if t:
                check=t in check_fields
                if check:target(cpu,mirror,bool(hits&(1<<contacts)))
                before=word('mk_blocks',0) if guarded else word('mk_hits',1)
                field(guarded)
                after=word('mk_blocks',0) if guarded else word('mk_hits',1)
                if after!=before:
                    assert after==before+1 and check,(f,mirror,low,t,'spurious/repeated strike',before,after)
                    observed.append(t)
                if check:
                    hit=bool(hits&(1<<contacts));contacts+=1
                    assert bool(raw('mk_hit_latched')[1])==hit,(f,mirror,low,t,'actual collision result',hit)
                    if hit:assert raw('mk_skill_step')[1]==(2 if guarded else 1)
            pose=word('mk_dispatch_pose',1)
            assert frames[slot]['frames'][pose]==trace.poses[t],(f,mirror,low,name,t,'source display picture',pose,trace.poses[t],list(raw('cpu_native_rapid',4)))
            assert raw('cpu_native_unbound',1)==b'\0' and raw('mk_action')[1]==1
            assert raw('mk_action_tick')[1]==0 and raw('mk_no_block')[1]
         assert observed==[t for n,t in enumerate(check_fields) if hits&(1<<n)],(f,mirror,low,name,observed,check_fields)
         target(cpu,mirror,False)
         entry_bound='CpuEntryAttack' in symbols
         if entry_bound:
            # Isolate the leaf return from a newly selected attack: request
            # the source turnaround before its hangout RNG.
            pair('attack_facing',1,raw('attack_facing')[1]^1)
         field()
         assert raw('mk_action')[1]==0 and raw('cpu_native_rapid',1)==b'\0'
         assert raw('cpu_native_unbound',1)==bytes([0 if entry_bound else 19])
         if entry_bound:assert raw('cpu_native_entry',1)==b'\x0c','source rapid return must start turnaround in the same wake'
         assert frames[slot]['frames'][word('native_walk_saved',1)&32767]==trace.poses[trace.time-1]
         assert raw('cpu_native_rng',6)==struct.pack('<HHH',1,2,3)
         cases.append(dict(test='native rapid versus executed source fields',fighter=f,mirror=mirror,low=low,dispatch_first=first,pattern=name,checks=check_fields,contacts=observed,exit_field=trace.time,source_picture_fields=trace.time,stationary_target_injected=True))
      print('Native rapid field traces passed:',f,flush=True)
    for first in (0,1):
      for low in (0,1):
        cpu=prepare(1,False,low,first)
        for _ in range(4):field()
        pair('mk_react_pending',1,3);field()
        assert raw('cpu_native_rapid',1)==b'\0' and raw('mk_reaction')[1]
        assert not raw('cpu_native_unbound',1)[0] and raw('mk_action')[1]!=1
        cases.append(dict(test='incoming reaction cancels rapid process',dispatch_first=first,low=low))
    return dict(passed=True,cases=cases,production_ready=False,
        scope='128 injected leaf traces over all eight fighters, both hands and directions, plus four incoming-reaction interruptions. Original C provides every picture/check/exit field. Stable victim restoration isolates hit/block timing. Natural AI, full exit dispatcher, hardware latency and shared RNG ordering remain separate.')
