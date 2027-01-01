"""Short, cycle-counted display/logic benchmark on all supported fighters."""
from native_fixture import Scene
import struct


def exercise(api,symbols,reset):
    s=Scene(api,symbols);cases=[]
    def word(n):return int.from_bytes(s.raw(n,2),'little')
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    for f in (1,2,3,4,5,6,7,8):
        reset(f);base=s.camera()>>16
        s.place_roots([(base+80)<<16,(base+240)<<16]);s.face_players();s.store('mk_no_repell',[255])
        for _ in range(3):run('mk_presented')
        start=api.command('READ_REGS')['cycle'];old_video=word('vsync_counter');old_logic=word('mk_game_ticks')
        previous=old_video;gaps=[]
        for _ in range(24):
            run('mk_presented');now=word('vsync_counter');gaps.append((now-previous)&65535);previous=now
        elapsed=api.command('READ_REGS')['cycle']-start
        video=(word('vsync_counter')-old_video)&65535;logic=(word('mk_game_ticks')-old_logic)&65535
        assert abs(video-logic)<=1,('logic departed from the60Hz clock',f,video,logic)
        rate=24*28636360/elapsed
        cases.append(dict(fighter=f,display_hz=rate,display_fields=gaps,video_fields=video,logic_fields=logic))
        print('Display/logic cadence',f,round(rate,2),video,logic,flush=True)
    return dict(passed=True,cases=cases,target_display_hz=30,input_logic_hz=60)
