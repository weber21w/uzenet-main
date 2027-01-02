"""Natural native clone lifetime, with and without visual burst drawing."""
import struct
from native_fixture import Scene

def exercise(api,symbols,reset):
    s=Scene(api,symbols);cases=[]
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def raw(n,size=1):return s.raw(n,size)
    def word(n):return int.from_bytes(raw(n,2),'little')
    def sample():return dict(cycle=api.command('READ_REGS')['cycle'],video=word('vsync_counter'),logic=word('mk_game_ticks'),display=word('mk_presentations'),effects=raw('mk_freeze_count')[0])
    for enabled in (False,True):
        reset(2);s.store('mk_no_repell',[255]);s.store('mk_no_combos',[1])
        camera=s.camera()>>16;s.place_roots([(camera+140)<<16,(camera+310)<<16]);s.face_players()
        for _ in range(4):run('mk_presented')
        frames=[sample()]
        for field in range(128):
            run('mk_input_ready')
            if field==0:
                s.store('motion_history',struct.pack('<HH',0x23,0));s.store('motion_age',[49,0]);s.store('motion_total',[0,0])
            s.store('mk_input_raw',struct.pack('<HH',1 if field==0 else 0,0));run('mk_simulated')
            if field==0:assert raw('mk_freeze_count')==b'\1' and raw('mk_action',2)[0]==12,'Native clone benchmark entry failed'
            if not enabled:s.store('mk_freeze_count',[0])
            frames.append(sample())
        assert frames[-1]['effects']==0,'Natural clone death burst exceeded the source lifetime'
        assert frames[-1]['logic']-frames[0]['logic']==128,'Benchmark did not execute128 native logic visits'
        windows=[]
        for name,first,last in (('creation burst',0,36),('held clone',36,87),('death burst',87,124),('whole sequence',0,128)):
            a,b=frames[first],frames[last];seconds=(b['cycle']-a['cycle'])/28636360
            video=(b['video']-a['video'])&65535;logic=(b['logic']-a['logic'])&65535
            assert abs(video-logic)<=1,('natural effect sequence lost logic fields',enabled,name,video,logic)
            windows.append(dict(phase=name,display_hz=((b['display']-a['display'])&65535)/seconds,video_fields=video,logic_fields=logic,seconds=seconds))
        cases.append(dict(burst_drawing=enabled,windows=windows,frames=frames))
        print('Natural clone cadence:',enabled,[(w['phase'],round(w['display_hz'],2)) for w in windows],flush=True)
    return dict(passed=True,cases=cases,target_display_hz=30,logic_hz=60,scope='Native LP clone entry, unmodified owner movement/child lifetime and automatic death;128 logic fields. Disabled case suppresses visual pool only as a diagnostic control. Not a full-game or hardware performance claim.')
