"""MKMAIN master_mercy_entry's process clock and native round_is_over bars.

CLOCK_SPEED is eleven sleeps of three fields in one-on-one. The doubled
interval belongs to mode_of_play==1 (two-on-two), not human versus CPU.
"""
import struct
from native_fixture import Scene
from source_damage_freeze import display_damage


def exercise(api,symbols,reset):
    scene=Scene(api,symbols);cases=[];desired=[0,0]
    def raw(n,c=2):return scene.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n):return int.from_bytes(raw(n),'little')
    def write(n,v):scene.write(n,v)
    def run(n):
        api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field():
        run('mk_input_ready');write('mk_input_raw',struct.pack('<HH',*desired));run('mk_simulated')
    def begin(mode=1,fighter=1,timer=99,phase=0):
        desired[:]=[0,0];reset(fighter)
        write('mk_match_done',[0]);write('mk_game_mode',[mode]);write('mk_round_wins',[0,0])
        write('mk_round_winner',[255]);write('mk_flawless',[0]);write('mk_no_combos',[1])
        write('mk_x',[0,112]);write('mk_no_repell',[255])
        # Keep the CPU busy without influencing the clock or other fighter.
        write('mk_action',[0,14]);write('mk_stun',[0,250])
        write('mk_timer',[timer]);write('clock_fraction',[phase])
    guard=symbols['__bss_end']&4095
    api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    same_video=0
    for mode in (0,1):
        begin(mode);last_video=None
        for n in range(1,100):
            field();video=word('vsync_counter')
            if video==last_video:same_video+=1
            last_video=video
            assert val('mk_timer')==99-n//33,(mode,n,'native digit interval',val('mk_timer'))
            assert val('clock_fraction')==n%33,(mode,n,'native process remainder')
            assert not val('mk_timeout') and not val('mk_round_state')
        cases.append(dict(test='three complete native33-field countdown intervals, every field',cpu=not mode))
    # The independent renderer normally consumes one sample every field.
    # Explicitly place three timestamped samples at the consumer entry to
    # exercise backlog handling rather than depending on a slow compositor.
    if 'ConsumeInput' in symbols:
        begin();run('ConsumeInput');irq=word('input_irq_tick')
        q=bytearray(36)
        for i in range(3):struct.pack_into('<H',q,i*2,(((irq-2+i)&15)<<12))
        q[16]=3
        api.command(f'WRITE_MEM SRAM {(symbols["walk_cache"]&4095)+192} '+' '.join(map(str,q)))
        write('mk_input_clock',struct.pack('<H',((irq-3)&65535)*55//60))
        video=[]
        for n in range(1,4):
            run('mk_simulated');video.append(word('vsync_counter'))
            assert val('mk_timer')==99 and val('clock_fraction')==n,'queued field changed the native timer rate'
        same_video+=sum(a==b for a,b in zip(video,video[1:]))
    assert same_video>0,'clock fixture did not exercise queued simulation catch-up'
    cases.append(dict(test='timer advances once per captured gameplay sample during explicit same-video catch-up',same_video_dispatches=same_video))
    # Decimal rollovers include the last digit; no extra sleep at a tens edge.
    for timer in (99,90,80,70,60,50,40,30,20,10,2):
        begin(timer=timer,phase=31);field()
        assert val('mk_timer')==timer and val('clock_fraction')==32
        field();assert val('mk_timer')==timer-1 and not val('clock_fraction')
        field();assert val('mk_timer')==timer-1 and val('clock_fraction')==1
        cases.append(dict(test='digit/tens rollover retains exact last sleep and next remainder',timer=timer))
    for state in (1,2,3,4,5,6,7):
        begin(timer=70,phase=17);write('mk_round_state',[state]);write('mk_round_tick',[0,0]);write('mk_round_winner',[0])
        for _ in range(5):field()
        assert val('mk_timer')==70 and val('clock_fraction')==17,(state,'inactive round consumed process clock')
        write('mk_round_state',[0]);field()
        assert val('mk_timer')==70 and val('clock_fraction')==18
        cases.append(dict(test='intro/finish/result states suspend the clock without losing remainder',state=state))
    # Actual RoundAdvance calls CombatReset: a new round gets a fresh sleep.
    begin(timer=64,phase=25);write('mk_round_state',[2]);write('mk_round_tick',[119,0])
    write('mk_round_winner',[0]);write('mk_ending_done',[1,1]);write('mk_sfx',[255]);field()
    assert val('mk_round_state')==3 and val('mk_timer')==99 and not val('clock_fraction')
    write('mk_round_state',[4]);write('mk_round_tick',[44,0]);write('mk_sfx',[255]);field()
    assert not val('mk_round_state') and val('mk_timer')==99 and not val('clock_fraction')
    for n in range(1,34):
        field();assert val('mk_timer')==99-int(n==33) and val('clock_fraction')==n%33
    cases.append(dict(test='real round reset and Fight-to-control transition start a fresh33-field clock'))
    # Native damage maps to a HUD quotient and a retained remainder. Pairs
    #1/2 and66/67 intentionally look tied on the inherited 100-point bar.
    pairs=((1,2),(2,1),(66,67),(67,66),(0,1),(1,0),(50,50),(165,164),(164,165))
    for i,damage in enumerate(pairs):
        begin(mode=i&1,fighter=(1,2,3,5)[i%4],timer=1,phase=32)
        values=[display_damage(n) for n in damage]
        write('mk_damage',struct.pack('<HH',*[n[0] for n in values]));write('mk_psx_fraction',[n[1] for n in values])
        expected=255 if damage[0]==damage[1] else int(damage[0]>damage[1])
        field()
        assert val('mk_timer')==0 and val('mk_timeout') and val('mk_round_state')==2
        assert val('mk_round_winner')==expected,(damage,values,'rounded HUD chose timeout result',val('mk_round_winner'))
        assert not val('mk_flawless'),'timeout incorrectly became flawless'
        if expected!=255:
            assert val('mk_round_wins',expected)==1
            assert not val('mk_action',expected) and not val('mk_reaction',expected)
        cases.append(dict(test='timeout uses full native strength, not rounded HUD; no flawless',native_damage=list(damage),winner=expected))
    # Pause must preserve both the clock sleep and the sampled gameplay count.
    begin(timer=70,phase=17)
    api.command('SET_INPUT 0 8 120');run('mk_pause_ready');api.command('CLEAR_INPUT 0')
    sleep=val('clock_fraction');timer=val('mk_timer');ticks=word('mk_game_ticks')
    api.frames(17)
    assert val('mk_paused') and val('clock_fraction')==sleep and val('mk_timer')==timer
    assert word('mk_game_ticks')==ticks
    api.command('SET_INPUT 0 1 120');api.frames(6);api.command('CLEAR_INPUT 0');api.frames(3);run('mk_simulated')
    elapsed=(word('mk_game_ticks')-ticks)&65535
    assert not val('mk_paused') and 0<elapsed<20
    assert val('mk_timer')==timer-(sleep+elapsed)//33 and val('clock_fraction')==(sleep+elapsed)%33
    cases.append(dict(test='real pause suspends clock and resumes retained sleep using captured samples',resumed_fields=elapsed))
    assert api.memory('SRAM',guard,16)==bytes([165])*16,'clock stack guard overwritten'
    print(f'Native round clock checks passed: {len(cases)} cases',flush=True)
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
