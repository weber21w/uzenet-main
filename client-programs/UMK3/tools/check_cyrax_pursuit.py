"""Actual AVR pursuit steering, PC sleep, close counter, cancel and landing."""
import json,struct
from native_fixture import Scene
from native_picture import asset_dir
from source_robo_pursuit import Pursuit


def exercise(api,symbols,reset):
    out=asset_dir();s=Scene(api,symbols);cases=[]
    poses=json.loads((out/'air-slam.json').read_text())['robot_air']['grab_frames']
    def val(n,p=0):return s.raw(n,2)[p]
    def word(n,p=0,signed=False):return int.from_bytes(s.raw(n,4)[p*2:p*2+2],'little',signed=signed)
    def pair(n,p,v):b=list(s.raw(n,2));b[p]=v;s.store(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',s.raw(n,4)));b[p]=v&65535;s.store(n,struct.pack('<HH',*b))
    def y(p):return (word('mk_prop_y',p,True)<<16)+word('mk_jump_fraction',p)
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(p=0,key=0):
        run('mk_input_ready');keys=[0,0];keys[p]=key;s.store('mk_input_raw',struct.pack('<HH',*keys))
        # Isolate the process from the separately checked global repell
        # pass; its steering still reads the actual roots on every wake.
        s.store('mk_no_repell',[240]);run('mk_simulated')
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for p in (0,1):
     for mirror in (False,True):
      for first in (p,1-p):
       for variant in ('close','far','grounded','coincident'):
        reset(4,mirror);t=1-p;s.store('mk_dispatch_first',[first]);s.store('mk_no_combos',[1])
        points=[0,0];points[p]=((s.camera()>>16)+160)*65536+12345
        distance=140 if variant=='far' else 40
        points[t]=points[p]+(-distance if mirror else distance)*65536+41976
        s.place_roots(points);s.face_players()
        pair('mk_action',t,14);pair('mk_stun',t,240);words('mk_prop_y',t,-100);words('mk_jump_fraction',t,54321)
        words('frozen_pose',t,word('mk_dispatch_pose',t))
        for key in (32,0,64 if mirror else 128,0):field(p,key)
        oracle=Pursuit(s.q16(p),word('mk_jump_fraction',p))
        for age in range(100):
            if variant=='grounded' and age==6:words('mk_prop_y',t,0)
            if variant=='coincident' and age==6:
                q=[s.q16(0)+48*65536,s.q16(1)+48*65536];q[t]=q[p];s.place_roots(q)
                words('mk_prop_y',t,y(p)//65536)
            target=(s.q16(t),y(t));airborne=target[1]//65536!=0
            expected=oracle.visit(target,airborne)
            # The engine's source-derived wall clamp remains enabled even
            # when repell is suppressed. A long cancel flight can reach it.
            q=[s.q16(0),s.q16(1)];q[p]=expected['pre'][0]
            speeds=[0,0];speeds[p]=expected['vx']
            oracle.x=s.no_repell_step(q,speeds)[p]
            expected['post']=(oracle.x,expected['post'][1])
            pair('mk_stun',t,240);field(p,2048 if not age else 0)
            if not age:assert val('mk_action',p)==12 and val('mk_strike_kind',p)==20,'pursuit command failed'
            assert s.q16(p)==expected['post'][0],('pursuit full X',p,mirror,first,variant,age,s.q16(p),expected)
            assert y(p)==expected['post'][1],('pursuit full Y',p,mirror,first,variant,age,y(p),expected)
            if expected['landing'] is None:
                assert word('mk_dispatch_pose',p)==poses[expected['picture_index']],('pursuit picture',p,mirror,first,variant,age)
                assert bool(val('mk_prop_ready',p)&64)==expected['lp_enabled'],('PC_ROBO_AIR sleep',p,mirror,first,variant,age)
                if expected['cancel'] is None:assert val('mk_skill_step',p)==oracle.close,'six-close-wake budget'
            else:break
        else:raise AssertionError(('pursuit did not land',p,mirror,variant))
        cases.append(dict(player=p,mirror=mirror,first=first,variant=variant,cancel=oracle.cancel,landing=oracle.landing))
      print('Cyrax native pursuit passed',p,mirror,flush=True)
    assert api.memory('SRAM',guard,16)==bytes([165])*16,'Cyrax pursuit stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
