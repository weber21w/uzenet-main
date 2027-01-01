"""Longer render diagnostic with matched initial stage/stance phases.

Use check_port --feature phase_cadence_avr. This is a diagnostic, not a
substitute for pixels, input latency, busy scenes or full gameplay validation.
"""
import struct
from native_fixture import Scene

def exercise(api,symbols,reset):
    s=Scene(api,symbols);cases=[];presentations=120
    def word(n):return int.from_bytes(s.raw(n,2),'little')
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    for f in (1,2,3,4,5,6,7,8):
        for phase in (0,40,80):
            reset(f);base=s.camera()>>16
            s.place_roots([(base+80)<<16,(base+240)<<16]);s.face_players();s.store('mk_no_repell',[255])
            s.store('mk_world_tick',struct.pack('<H',phase));s.store('mk_idle_age',[1,1]);s.store('valid',[0,0])
            for _ in range(2):run('mk_presented')
            before=api.command('READ_REGS')['cycle'];video=word('vsync_counter');logic=word('mk_game_ticks');previous=video;gaps={}
            for _ in range(presentations):
                run('mk_presented');now=word('vsync_counter');gap=(now-previous)&65535;previous=now;gaps[gap]=gaps.get(gap,0)+1
            elapsed=api.command('READ_REGS')['cycle']-before
            video=(word('vsync_counter')-video)&65535;logic=(word('mk_game_ticks')-logic)&65535
            assert abs(video-logic)<=1,('logic departed from60Hz',f,phase,video,logic)
            cases.append(dict(fighter=f,initial_world_phase=phase,presentations=presentations,cycles=elapsed,
                display_hz=presentations*28636360/elapsed,video_fields=video,logic_fields=logic,gaps=gaps))
            print('Phase cadence:',f,phase,round(cases[-1]['display_hz'],3),flush=True)
    return dict(passed=True,cases=cases,target_display_hz=30,input_logic_hz=60,
        scope='Diagnostic: 120 presentations at each of three initialized stage phases per fighter. Natural 60Hz simulation/animation thereafter. No pixel, busy-scene, latency or hardware parity claim.')
