"""Physical pause while a naturally-created native clone burst is active."""
import struct
from native_fixture import Scene

def exercise(api,symbols,reset):
    s=Scene(api,symbols)
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def raw(n,size):return s.raw(n,size)
    reset(2);s.store('mk_no_repell',[255])
    camera=s.camera()>>16;s.place_roots([(camera+80)<<16,(camera+260)<<16]);s.face_players()
    run('mk_input_ready');s.store('motion_history',struct.pack('<HH',0x23,0));s.store('motion_age',[49,0]);s.store('motion_total',[0,0]);s.store('mk_input_raw',struct.pack('<HH',1,0));run('mk_simulated')
    assert raw('mk_freeze_count',1)==b'\1','Physical clone command did not create a burst'
    run('mk_presented');api.command('SET_INPUT 0 8 120');run('mk_pause_ready')
    assert raw('mk_paused',1)==b'\1' and raw('mk_freeze_count',1)!=b'\0','Pause missed the active burst'
    tick=raw('mk_game_ticks',2);state=raw('mk_freeze_blast',30)
    snapshot=raw('freeze_draw',60) if 'freeze_draw' in symbols else api.memory('SPIRAM',0x3ff000,30)
    api.command('CLEAR_INPUT 0');api.frames(8);run('mk_pause_ready')
    assert raw('mk_game_ticks',2)==tick and raw('mk_freeze_blast',30)==state,'Native burst advanced while paused'
    after=raw('freeze_draw',60) if 'freeze_draw' in symbols else api.memory('SPIRAM',0x3ff000,30)
    assert after==snapshot,'Pause drawing changed the captured burst descriptors'
    api.command('SET_INPUT 0 8 120');run('mk_world_clock_ready');api.command('CLEAR_INPUT 0')
    assert raw('mk_paused',1)==b'\0','Physical Start did not resume'
    for _ in range(3):run('mk_presented')
    for n,size in (('mk_audio_underflows',1),('audio_music_underruns',1),('audio_sfx_underruns',2)):
        assert raw(n,size)==bytes(size),(n,'pause with active burst starved audio')
    return dict(passed=True,physical_native_clone=True,paused_fields=8,logic_and_effect_frozen=True,captured_descriptors_preserved=True,scope='Physical native clone producer and Start pause/resume with active freeze art; pause panel pixels and remaining arenas are separate checks.')
