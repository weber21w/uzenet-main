"""MKSONY sampled 55Hz phase, two-open close filter and direction queues.

Runs on the linked AVR. Layout helpers only place actors; all button samples
pass through CombatKeys/MotionInput/ExtendedInput before assertions.
"""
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
    def cancel(p):
        pair('mk_button_mode',p,1)
        for n in ('mk_action','mk_action_tick','mk_hit_latched','mk_skill_step','mk_skill_tick','mk_stance','mk_punch_pending','mk_combo_phase','mk_native_jump','mk_reaction'):pair(n,p,0)
    guard=symbols['__bss_end']&4095
    api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    # The ISR clock and each queued phase must agree even when the compositor
    # has batched samples. Waiting for simulation must not invent a new phase.
    prepare();write('motion_last_age',[0,0]);phases=[]
    for _ in range(72):
        run('mk_input_ready')
        q=api.memory('SRAM',(symbols['walk_cache']&4095)+192,36)
        lag=(q[16]-q[17])&255
        irq=int.from_bytes(raw('input_irq_tick',2),'little')
        phase=val('mk_input_phase');tick=val('mk_input_tick')
        assert phase==(irq-lag)%12,('queued sample lost its original timestamp',phase,irq,lag)
        assert tick==int(phase!=1)
        if phases:assert phase==(phases[-1]+1)%12,('nonsequential captured phase',phases[-1],phase)
        phases.append(phase);write('mk_input_raw',[0]*4);run('mk_simulated')
    assert raw('motion_last_age',2)==bytes([66,66]),('55Hz interval ages',list(raw('motion_last_age',2)))
    cases.append(dict(test='72 sampled video fields retain captured phase through FIFO catch-up and age exactly 66 ticks',phases=phases))
    for p in (0,1):
        for button,action in ((2,1),(1,1),(512,2),(256,2)):
            for released in (0,1,2):
                prepare();desired[p]=button;field();assert val('mk_action',p)==action,(p,button,'first close')
                cancel(p)
                desired[p]=0
                for _ in range(released):field()
                desired[p]=button;field()
                assert bool(val('mk_action',p))==(released>=2),(p,button,released,'two-open close filter',list(raw('mk_action',2)))
                cases.append(dict(test='native face-button close requires two previous open samples',player=p,button=button,released_fields=released))
    for p in (0,1):
        for mirror in (False,True):
            prepare(mirror=mirror);face=scene.world()[p]>scene.world()[1-p];forward=64 if face else 128
            absolute=3 if forward==64 else 1
            desired[p]=forward;field();assert word('motion_history',p)==absolute
            desired[p]=0;field();desired[p]=forward;field()
            assert word('motion_history',p)==absolute,'one-field neutral incorrectly queued a second direction close'
            desired[p]=0;field();field();desired[p]=forward;field()
            assert word('motion_history',p)==absolute*0x11,'two-field neutral did not queue two absolute direction closes'
            cases.append(dict(test='native direction close uses the same two-open rule',player=p,mirror=mirror))
            prepare(mirror=mirror);desired[p]=32;field();desired[p]=32|forward;field()
            assert word('motion_history',p)==0x20+absolute,('new horizontal close was hidden by held Down',p,mirror,word('motion_history',p))
            cases.append(dict(test='direction queue accepts a new close while another direction remains held',player=p,mirror=mirror))
            prepare(mirror=mirror);desired[p]=32|forward;field()
            expected=0x23 if forward==64 else 0x12
            assert word('motion_history',p)==expected,('native simultaneous direction order',p,mirror,word('motion_history',p),expected)
            cases.append(dict(test='simultaneous direction closes follow MKSONY/MKINIT/MKOS order',player=p,mirror=mirror))
    prepare();write('mk_action',[14,0]);write('mk_stun',[250,0])
    desired[0]=32;field();desired[0]=32|64;field()
    assert word('motion_history')==0x23,'reaction discarded accepted direction closes'
    cancel(0);desired[0]=2;field()
    assert val('mk_action')==11,'fresh post-reaction button could not use the native direction queue'
    cases.append(dict(test='reaction preserves accepted directions for a fresh post-reaction special close'))
    # MOVES stick_look_lr chooses a table from the opponent's current full
    # position, after the queue has recorded absolute switches. Pin both roots
    # before each dispatch so walking, repel and render projection cannot hide
    # one-bit fractional comparisons or a crossing between two closes.
    def command(p,directions,sides,button=2,object_face=None,punch=None):
        prepare(5);t=1-p
        pair('mk_action',t,14);pair('mk_stun',t,250)
        write('mk_prop_y',struct.pack('<hh',*[-180 if n==t else 0 for n in (0,1)]))
        base=(scene.camera()>>16)+160
        def pinned(side):
            points=[base<<16]*2;points[t]+=side;scene.place_roots(points)
            if object_face is not None:pair('attack_facing',p,object_face)
            field()
        if punch is not None:
            desired[p]=punch|2048;pinned(sides[0])
            assert val('mk_action',p)==1 and val('mk_strike_kind',p)<2
            desired[p]=0;pinned(sides[0]);pinned(sides[0])
            pair('mk_projectile',p,6);pair('mk_projectile_age',p,2)
            write('mk_projectile_x',struct.pack('<hh',base,base))
            write('mk_projectile_y',struct.pack('<hh',-220,-220))
        for direction,side in zip(directions,sides):
            desired[p]=direction;pinned(side)
            desired[p]=0;pinned(side);pinned(side)
        history=word('motion_history',p)
        desired[p]=button;pinned(sides[-1]);desired[p]=0
        return val('mk_action',p)==11 and val('mk_strike_kind',p)==(12 if button==1 else 0),history
    for p in (0,1):
        # Each close was Forward when pressed, but the absolute pair is mixed.
        accepted,h=command(p,[128,64],[70<<16,-(70<<16)])
        assert h==0x13 and not accepted,('crossing rewrote old directions as Forward',p,h)
        cases.append(dict(test='crossing between direction closes rejects mixed absolute command',player=p))
        for right in (False,True):
            direction=128 if right else 64;delta=(70 if right else -70)<<16
            # First close is away. The table at the final button sees both as
            # Forward: native queues must not remember the old relative side.
            accepted,h=command(p,[direction,direction],[-delta,delta],button=1)
            assert h==(0x11 if right else 0x33) and accepted,('command did not reselect facing table',p,right,h)
            cases.append(dict(test='crossing reinterprets complete absolute queue at button dispatch',player=p,right=right))
        for delta in (-1,0,1):
            for right in (False,True):
                direction=128 if right else 64
                accepted,h=command(p,[direction,direction],[delta,delta])
                assert accepted==(right==(delta>0)),('strict full-position side check',p,delta,right,h)
                cases.append(dict(test='command side uses full native fraction; equal roots choose left table',player=p,root_difference=delta,right=right))
        for right in (False,True):
            direction=128 if right else 64;delta=(70 if right else -70)<<16
            accepted,h=command(p,[direction,direction],[delta,delta],object_face=int(right))
            assert accepted,('command table followed stale object facing',p,right,h)
            cases.append(dict(test='command table ignores stale sprite facing',player=p,right=right))
        for punch in (1,2):
            for trigger in (1,2):
                accepted,h=command(p,[128,128],[70<<16,70<<16],button=trigger,punch=punch)
                assert accepted and val('mk_action',p)==11 and val('mk_strike_kind',p)==(12 if trigger==1 else 0),('native cast waited for an older projectile',p,punch,trigger,h)
                assert val('mk_projectile',p)==6
                cases.append(dict(test='native cast cancels ordinary punch while older fireball continues',player=p,punch=punch,trigger=trigger))
    from check_punch_cancels import exercise as check_cancels
    cases.extend(check_cancels(api,symbols,reset)['cases'])
    # Native irq_tick stops during pause; the system video counter keeps moving.
    for p in (0,1):api.command(f'CLEAR_INPUT {p}')
    api.command('SET_INPUT 0 8 120');run('mk_pause_ready');api.command('CLEAR_INPUT 0')
    paused=raw('input_irq_tick',2);api.frames(17)
    assert val('mk_paused')==1 and raw('input_irq_tick',2)==paused,'55Hz input clock advanced while paused'
    api.command('SET_INPUT 0 1 120');api.frames(6);api.command('CLEAR_INPUT 0');api.frames(3);run('mk_simulated')
    assert val('mk_paused')==0 and raw('input_irq_tick',2)!=paused
    cases.append(dict(test='sample clock freezes during pause and resumes without ageing the paused interval'))
    assert api.memory('SRAM',guard,16)==bytes([165])*16,'input timing stack guard overwritten'
    print(f'Native sampled input timing checks passed: {len(cases)} cases',flush=True)
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
