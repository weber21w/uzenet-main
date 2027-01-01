"""Actual kernel/video full-frame audio cadence, with foreground playback."""
from native_fixture import Scene


def exercise(api,symbols,reset):
    s=Scene(api,symbols);cases=[]
    def run(name):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[name]//2}');api.wait()
    for fighter in (1,5,8):
        reset(fighter);run('walk_video')
        for field in range(3):
            api.command('PROFILE CLEAR');api.command('PROFILE ON');run('walk_video');api.command('PROFILE OFF')
            samples=api.command(f'READ_PROFILE {symbols["audio_mix_three"]//2} 1')['samples'][0]['hits']
            calls=api.command(f'READ_PROFILE {symbols["update_sound"]//2} 1')['samples'][0]['hits']
            assert samples==calls==262,(fighter,field,samples,calls,'Missing or duplicated line sample')
            assert s.raw('audio_music_underruns',1)==bytes(1) and s.raw('audio_sfx_underruns',2)==bytes(2)
            cases.append(dict(fighter=fighter,field=field,pwm_samples=samples,mixer_calls=calls))
    return dict(passed=True,cases=cases,samples_per_field=262,scope='Nine exact raster periods through the actual video kernel across three fighter scenes; one mixed sample on every normal/full-line vertical slot, no underruns. Exact PWM offsets and all three pulse modes are checked separately on linked instructions.')
