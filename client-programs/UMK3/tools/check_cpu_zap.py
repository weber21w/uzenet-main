"""Native default CPU projectile entries through the existing cast engine.

Original C supplies the selected zap ID; independently exported supplied-heap
scripts supply every caster picture and release/return field. Entries and
remote frozen targets are injected; this is not a natural-match AI proof.
"""
import ctypes,json,os,struct
from native_fixture import Scene
from native_picture import asset_dir
from test_source_cpu_zap import NativeDefaultZap,OCHARS,DEFAULT_ZAPS

ROSTER=(1,2,3,5,6,4,7,8)
# Reused projectile catalogue: net/grenade/spear use dedicated engine slots.
PROJECTILES=(2,3,4,6,7,15,17,18)

def exercise(api,symbols,reset):
    NativeDefaultZap.setUpClass()
    try:return _exercise(api,symbols,reset,NativeDefaultZap())
    finally:NativeDefaultZap.tearDownClass()

def _exercise(api,symbols,reset,source):
    s=Scene(api,symbols);out=asset_dir();cases=[];rng=struct.pack('<HHH',1,2,3)
    casts=json.loads((out/'casts.json').read_text())
    def raw(n,z=2):return s.raw(n,z)
    def one(n,i,v):a=bytearray(raw(n));a[i]=v;s.store(n,a)
    def word(n,i,v):a=list(struct.unpack('<HH',raw(n,4)));a[i]=v&65535;s.store(n,struct.pack('<HH',*a))
    def value(n,i=1):return raw(n)[i]
    def picture():return struct.unpack('<HH',raw('mk_dispatch_pose',4))[1]
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def inputs():run('mk_input_ready');s.store('mk_input_raw',bytes(4))
    def field():inputs();run('mk_simulated')
    def setup(slot,mirror,first):
        f=ROSTER[slot];reset(f,mirror)
        s.store('mk_no_repell',[255]);s.store('mk_no_combos',[1]);s.store('mk_dispatch_first',[first])
        cpu=((s.limits()['left']+300)<<16)|0xace1
        s.place_roots([cpu+((-220 if mirror else 220)<<16),cpu]);s.face_players()
        for n in ('cpu_native_unbound','cpu_native_moving','cpu_native_entry'):s.store(n,[0])
        s.store('cpu_native_leaf',[13]);s.store('cpu_native_move',bytes(6));s.store('cpu_native_rapid',bytes(4))
        s.store('cpu_native_seeded',[1]);s.store('cpu_native_hangouts',[0]);s.store('cpu_native_rng',rng)
        s.store('mk_game_mode',[0]);profile=slot%3 if 'mk_difficulty' in symbols else 1
        if 'mk_difficulty' in symbols:s.store('mk_difficulty',[profile])
        # A high remote target isolates casting from projectile/preflight
        # contact. The target's actual frozen controller still runs.
        one('mk_action',0,14);one('mk_stun',0,250);one('mk_launch_height',0,180)
        one('mk_idle_age',1,0);one('oldmotion',1,0);one('oldfighter',1,f)
        word('native_walk_saved',1,int(mirror)<<15)
        for n in ('mk_command_velocity','native_velocity','mk_object_velocity'):
            if n in symbols:s.store(n,bytes(8))
        rule=casts['liu_low'] if f==5 else casts['fighters'][slot]
        assert casts['fighters'][slot]['character']==OCHARS[slot]
        t=source.source(OCHARS[slot],(2,4,7)[profile],220)
        assert (t.result,t.allowed_queries,t.distance_queries)==(0x100|DEFAULT_ZAPS[slot],1,0)
        return f,cpu,rule
    def verify(f,cpu,rule,age,mirror):
        assert not raw('cpu_native_unbound',1)[0]
        assert raw('cpu_native_entry',1)==b'\x10' and value('mk_action')==11
        assert value('mk_strike_kind')==(12 if f==5 else 0)
        assert value('mk_action_tick')==age+1,(f,age,'cast clock',value('mk_action_tick'))
        assert picture()==(rule['frames'][age]&32767),(f,age,'source caster picture',picture(),rule['frames'][age])
        assert value('mk_dispatch_face')==int(mirror)
        assert s.q16(1)+(48<<16)==cpu,(f,age,'stationary full fractional root')
        assert raw('cpu_native_rng',6)==rng,'default zap must consume no counter RNG'
        if age<rule['release']:assert not value('mk_projectile'),(f,age,'early free projectile')
        elif age==rule['release']:
            expected=PROJECTILES[ROSTER.index(f)]
            assert value('mk_projectile')==expected and value('mk_projectile_age')==1,(f,age,'release visit',value('mk_projectile'),value('mk_projectile_age'))
    active=range(1) if os.environ.get('UMK3_CPU_ZAP_SMOKE') else range(8)
    for slot in active:
      for mirror in (False,True):
       for first in (0,1):
        f,cpu,rule=setup(slot,mirror,first)
        for age in range(rule['length']):
            field();verify(f,cpu,rule,age,mirror)
        # Stop before the entry query is executed, so a newly selected move
        # cannot hide a one-field late/early cast return.
        inputs();run('CpuEntryAttack');regs=api.command('READ_REGS')['regs']
        assert regs[22]==1 and not value('mk_action') and raw('cpu_native_entry',1)==b'\0'
        saved=struct.unpack('<HH',raw('native_walk_saved',4))[1]
        assert saved==((rule['frames'][-1]&32767)|(int(mirror)<<15))
        assert raw('cpu_native_rng',6)==rng
        cases.append(dict(test='every source-selected native cast field and same-wake NORMAL',fighter=f,mirror=mirror,dispatch_first=first,source_zap=DEFAULT_ZAPS[slot],fields=rule['length'],release=rule['release']))
      for released in (False,True):
       for first in (0,1):
        f,cpu,rule=setup(slot,False,first)
        for age in range(rule['release']+2 if released else 3):field()
        before=value('mk_projectile');assert bool(before)==released
        one('mk_react_pending',1,3);field()
        assert value('mk_reaction') and value('mk_action')!=11 and raw('cpu_native_entry',1)==b'\0'
        assert not raw('cpu_native_unbound',1)[0] and raw('cpu_native_rng',6)==rng
        if released:assert value('mk_projectile')==before,'released child belongs to its independent process'
        else:assert not value('mk_projectile'),'interrupted windup released a projectile'
        cases.append(dict(test='incoming reaction cancels caster ownership and preserves released child',fighter=f,released=released,dispatch_first=first))
      for winner in (2,6):
        mirror=bool(slot&1);f,cpu,rule=setup(slot,mirror,slot&1)
        for age in range(rule['length']):
            if age==3:s.store('mk_round_state',[winner]);s.store('mk_round_winner',[1])
            field();verify(f,cpu,rule,age,mirror)
        inputs();run('CpuEntryAttack')
        assert api.command('READ_REGS')['regs'][22]==1 and not value('mk_action')
        cases.append(dict(test='source-owned caster clock and image survive injected winner flag until return',fighter=f,winner_state=winner,fields=rule['length'],full_winner_transfer_verified=False))
      print('Native default CPU projectile fields passed:',ROSTER[slot],flush=True)
    for context in ('existing projectile','airborne','existing clone'):
        slot=1 if context=='existing clone' else 0;f,cpu,rule=setup(slot,False,0)
        if context=='existing projectile':one('mk_projectile',1,f+1);one('mk_projectile_age',1,1)
        elif context=='airborne':one('mk_launch_height',1,30)
        else:
            at=symbols['mk_clone']&4095
            # MkClone is packed 12 bytes; age at offset10, second actor.
            api.command(f'WRITE_MEM SRAM {at+12+10} 1')
        field()
        assert raw('cpu_native_unbound',1)==b'\x0d' and raw('cpu_native_entry',1)==b'\0' and value('mk_action')!=11
        assert raw('cpu_native_rng',6)==rng
        cases.append(dict(test='unbound zap context remains explicit without substitute move',context=context))
    return dict(passed=True,cases=cases,full_roster=len(active)==8,production_ready=False,
        scope='Injected default d_zap entries over all eight fighters, both directions/orders; original C default IDs and supplied-heap caster pictures/release/return. Incoming reaction, independent released child, full fractional root, no RNG, injected winner flags. Prior own projectile/clone and airborne entry remain explicit unbound contexts. No natural-match, full original winner-transfer or multiple-projectile parity claim.')
