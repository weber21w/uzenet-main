"""Verify complete capture cuts and actual AVR music segment/loop transitions."""
import json
import check_samsho4 as checks
from samsho4_music import CUTS
from samsho4_sync import SyncTrace

def exercise(api,symbols):
    meta=json.loads((checks.OUT/'assets.json').read_text());reference=json.loads((checks.OUT/'music-reference.json').read_text())
    for name,proof in reference['tracks'].items():assert abs(proof['end']-CUTS[name][2])<0.00001,(name,'Music shortened')
    def read(name,n=1):return api.memory('SRAM',symbols[name],n)
    def write(name,data):api.command(f'WRITE_MEM SRAM {symbols[name]&4095} '+' '.join(map(str,data)))
    def tap(port,button):
        api.command(f'SET_INPUT {port} 0 4');api.frames(5)
        api.command(f'SET_INPUT {port} {button} 4');api.frames(8)
    def scene(menu):
        for _ in range(1000):
            api.frames(10)
            if read('game_menu')==bytes([menu]) and read('walk_ready')==b'\1' and read('walk_error')==b'\0':return
        raise AssertionError(('Scene timeout',menu))
    cases=[]
    def boundaries(track,sync=None):
        first,end,loop=meta['audio_tracks'][track]
        for segment in range(first,end):
            entry=meta['audio_segments'][segment];expected=segment+1 if segment+1<end else loop
            # Advance the foreground producer to the end of a valid segment.
            # Its ring, consumer and interrupt timing continue normally.
            api.command(f'RUN_TO {symbols["scene_poses_done"]//2}');api.wait()
            if sync:sync.drain()
            write('producer_segment',[segment]);write('music_pos',list((entry['offset']+entry['quads']*4-4).to_bytes(4,'little')));write('music_left',[4,0,0,0])
            sync.frames(4) if sync else api.frames(4)
            actual=read('producer_segment')[0]
            assert actual==expected,(track,segment,actual,expected)
            if expected!=255:
                target=meta['audio_segments'][expected];position=int.from_bytes(read('music_pos',4),'little')
                assert target['offset']<=position<=target['offset']+target['quads']*4,(track,position,target)
                assert read('spiram_adpcm_music_active')==b'\1'
            assert read('audio_music_underruns')==b'\0' and read('audio_sfx_underruns',2)==b'\0\0'
            cases.append(dict(track=track,segment=segment,next=actual))
        print('Verified AVR music boundaries',track,end-first,flush=True)
    scene(2);boundaries(14);tap(0,128);tap(0,8);scene(1);boundaries(13)
    for opponent in (0,1,2,3,4,7,11):
        write('game_player',[0]);write('game_opponent',[opponent]);tap(0,256);tap(1,256);scene(0)
        trace=SyncTrace(api);boundaries(opponent,trace);trace.frames(20);trace.report(minimum_fields=20)
        tap(0,4);scene(1)
    return dict(passed=True,cases=cases,complete_capture_cuts=True,rate=reference['rate'],hardware_tested=False)

if __name__=='__main__':checks.exercise=exercise;checks.main('music-loop-checks.json')
