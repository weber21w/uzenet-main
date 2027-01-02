"""Bound sampled foreground refill gaps during real raster/logic execution.

Breakpoints pause only the host, so measured AVR cycles include scanout, bus
waits and IRQ work. This is a bounded scene sample, not a worst-case proof.
"""
from native_fixture import Scene


def exercise(api,symbols,reset):
    s=Scene(api,symbols);cases=[]
    def val(n,c=1):return int.from_bytes(s.raw(n,c),'little')
    def run(n):
        api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def sample(f,phase,count):
        run('mk_audio_refilled');previous=api.command('READ_REGS')['cycle']
        maximum=0;minimum=191;active_samples=0
        for _ in range(count):
            was_active=val('spiram_adpcm_music_active');run('mk_audio_refilled')
            now=api.command('READ_REGS')['cycle'];gap=now-previous;previous=now
            if was_active and val('spiram_adpcm_music_active'):
                maximum=max(maximum,gap);active_samples+=1
                minimum=min(minimum,(val('audio_music_head')-val('audio_music_tail'))%192)
            assert val('audio_music_underruns')==0 and s.raw('audio_sfx_underruns',2)==bytes(2),(f,phase,'starved')
        assert active_samples>0 and maximum<312*1820,(f,phase,'refill budget',maximum/1820)
        cases.append(dict(fighter=f,phase=phase,service_gaps=count,active_music_gaps=active_samples,
                          maximum_gap_cycles=maximum,maximum_gap_lines=maximum/1820,
                          minimum_music_queued_bytes_at_refill_return=minimum))
        print('Audio service gaps passed:',f,phase,round(maximum/1820,3),'lines',flush=True)
    for f in (1,2,3,5,6,4,7,8):
        reset(f);api.command('SET_INPUT 0 257 120');api.command('SET_INPUT 1 512 120')
        sample(f,'moving-and-attacking',192)
        api.command('CLEAR_INPUT 0');api.command('CLEAR_INPUT 1')
    reset(5);api.command('SET_INPUT 0 8 120');run('mk_pause_ready')
    api.command('CLEAR_INPUT 0');sample(5,'paused',12)
    # Paused AudioService returns can be less than a line apart. Twelve
    # visits do not ensure even one SNES latch; let the physical release
    # reach Pause's edge detector before sending the next Start close.
    tick=s.raw('mk_game_ticks',2)
    start_still_latched=bool(val('joypad1_status_lo',2)&8)
    api.frames(3);run('mk_pause_ready')
    assert not (val('joypad1_status_lo',2)&8),'Physical Start release was not latched'
    assert val('mk_paused')==1 and s.raw('mk_game_ticks',2)==tick,'Pause advanced gameplay during release'
    print('Pause release latched before next Start; was held:',start_still_latched,flush=True)
    api.command('SET_INPUT 0 8 120');run('mk_world_clock_ready');api.command('CLEAR_INPUT 0')
    assert val('mk_paused')==0,'Physical Start did not resume gameplay'
    return dict(passed=True,cases=cases,hsync_cycles=1820,refill_budget_lines=312,
                pause_start_held_after12_refills=start_still_latched,physical_release_latched=True,physical_resume_verified=True,
                scope='1536 sampled refill gaps in eight injected fighter scenes with held physical pads, plus12 paused gaps. Actual linked raster/foreground paths and no ring underruns. Includes bus waits; does not establish all matches, loading or all IRQ interleavings.')
