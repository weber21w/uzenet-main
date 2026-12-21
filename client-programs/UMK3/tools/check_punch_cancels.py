"""MOVES special_xfer eligibility during JOY_HI/LO_PUNCH; native queue retention."""
import struct
from native_fixture import Scene

def exercise(api,symbols,reset):
    scene=Scene(api,symbols);cases=[];desired=[0,0]
    def raw(n,c=1):return scene.raw(n,c)
    def val(n,p=0):return raw(n,2)[p]
    def word(n,p=0):return struct.unpack('<HH',raw(n,4))[p]
    def write(n,v):scene.write(n,v)
    def pair(n,p,v):a=list(raw(n,2));a[p]=v;write(n,a)
    def run(n):
        api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field():
        run('mk_input_ready');write('mk_input_raw',struct.pack('<HH',*desired));run('mk_simulated')
    def prepare(f=1,mirror=False):
        desired[:]=[0,0];reset(f,mirror);write('mk_x',[112,0] if mirror else [0,112]);write('mk_no_repell',[255]);write('previous',[0]*4);write('previous2',[0]*4)
    guard=symbols['__bss_end']&4095
    api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    # switch_queue is only reset at round setup, not by normal attacks.
    # JOY_HI/LO_PUNCH disable button vectors without init_special, so their
    # startup, strike sleeps and retract remain valid special_xfer targets.
    for f,trigger,dirs in ((1,2,[32,64]),(2,1,[32,128]),
                           (3,1,[32,128]),(5,2,[128,128]),(5,1,[128,128])):
        for mirror in (False,True):
            directions=[128 if d==64 else 64 if d==128 else d for d in dirs] if mirror else dirs
            for punch in (1,2):
                for before in (False,True):
                    p=int(mirror);t=1-p;prepare(f,mirror)
                    points=[0,0];base=(scene.camera()>>16)+160
                    points[p]=(base+(70 if mirror else -70))<<16
                    points[t]=(base+(-70 if mirror else 70))<<16
                    scene.place_roots(points);scene.face_players()
                    pair('mk_action',t,14);pair('mk_stun',t,250)
                    write('mk_prop_y',struct.pack('<hh',*[-180 if n==t else 0 for n in (0,1)]))
                    def step(key):desired[p]=key;field()
                    def prefix():
                        for direction in directions:step(direction);step(0);step(0)
                    def normal():
                        # Block makes this an illegal special combination;
                        # the ordinary standing-punch vector still executes.
                        step(punch|2048)
                        assert val('mk_action',p)==1 and val('mk_strike_kind',p)<2,(f,punch,'standing punch fixture')
                        if before:
                            assert word('motion_history',p),'normal attack erased native direction queue'
                        step(0);step(0)
                    if before:
                        prefix()
                        for _ in range(16):
                            if not val('mk_stance',p) and val('mk_button_mode',p)&3==1:break
                            step(0)
                        else:raise AssertionError('command-prefix duck did not return to stance')
                        normal()
                    else:normal();prefix()
                    assert val('mk_action',p)==1,'punch recovered before cancel test'
                    step(trigger)
                    assert val('mk_action',p)==11 and val('mk_action_tick',p)==1,(f,mirror,punch,before,'standing punch special_xfer failed',[(n,list(raw(n,4 if n in ('motion_history',) else 2))) for n in ('mk_action','mk_action_tick','mk_strike_kind','mk_button_mode','motion_history','motion_age','motion_total','mk_projectile')])
                    if f==5:assert val('mk_strike_kind',p)==(12 if trigger==1 else 0)
                    assert word('motion_history',p),'special transfer consumed native direction queue'
                    cases.append(dict(test='standing punch special transfer preserves absolute command queue',fighter=f,player=p,mirror=mirror,punch=punch,queue_before_punch=before,low=f==5 and trigger==1))
        print(f'Native standing-punch transfers passed for fighter {f}, trigger {trigger}',flush=True)
    assert api.memory('SRAM',guard,16)==bytes([165])*16,'punch cancel stack guard overwritten'
    print(f'Native standing-punch special transfers passed: {len(cases)} cases',flush=True)
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
