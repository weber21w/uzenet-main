"""Actual foreground producer across every fight-music segment and loop."""
import json,struct
from pathlib import Path
from native_picture import asset_dir
OUT=asset_dir()


def exercise(api,symbols,reset):
    info=json.loads((OUT/'audio.json').read_text());blob=(OUT/'AUDIO.DAT').read_bytes();cases=[]
    from native_fixture import Scene
    scene=Scene(api,symbols)
    def read(n,size=1):return scene.read(n,size)
    def val(n):return int.from_bytes(read(n),'little')
    def write(n,v):scene.write(n,v)
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    reset(1);write('mk_match_done',[0]);write('mk_round_state',[0]);write('mk_x',[0,112])
    for music in range(3):
        write('mk_stage',[music])
        for _ in range(6):
            run('mk_presented')
            # AudioRefill can now be visited inside a fighter process. A
            # requested stage may be selected before the next loader visit.
            if val('mk_music')==music and val('mk_loaded_music')==music:break
        assert val('mk_music')==music and val('mk_loaded_music')==music,(music,'music assets not ready',val('mk_music'),val('mk_loaded_music'))
        clip=info['clips'][music];packed=blob[clip['disk_offset']:clip['disk_offset']+clip['bytes']]
        assert api.memory('SPIRAM',info['music_slot'],len(packed))==packed
        first,end,loop=info['tracks'][music]
        write('spiram_adpcm_sfx_active',[0,0]);write('spiram_adpcm_sfx_volume',[0,0])
        write('sfx_left',[0]*4);write('queued_name',[255]);write('mk_sfx',[255])
        effects=read('audio_effects',2)
        # Accelerate to four bytes before each boundary. The actual compiled
        # producer performs the seek/reset/wrap and fills the real ISR ring.
        for segment in range(first,end):
            run('AudioRefill');write('spiram_adpcm_music_active',[0]);write('spiram_adpcm_music_volume',[0])
            current=info['segments'][segment];following=segment+1 if segment+1<end else loop
            nxt=info['segments'][following]
            write('producer_segment',[segment]);write('music_pos',struct.pack('<I',current['address']+current['quads']*4-4)[:symbols.get('mk_audio_address_bytes',4)])
            write('music_left',struct.pack('<I',4)[:symbols.get('mk_audio_address_bytes',4)]);write('audio_music_head',[0]);write('audio_music_tail',[0])
            write('audio_music_reset_pending',[0]);run('mk_audio_refilled')
            a=current['address']-info['music_slot']+current['quads']*4-4;b=nxt['address']-info['music_slot']
            expected=packed[a:a+4]+packed[b:b+187]
            assert read('audio_music_ring',191)==expected,(music,segment,'wrong bytes at music boundary')
            assert val('producer_segment')==following and val('audio_music_head')==191
            assert val('audio_music_reset_at')==4 and val('audio_music_reset_pending')==1
            assert read('audio_effects',2)==effects and read('spiram_adpcm_sfx_active',2)==bytes(2),'music loop triggered an announcer'
            cases.append(dict(music=music,segment=segment,next_segment=following,loop=following==loop,test='exact music bytes, decoder reset and no SFX'))
        print(f'Music segment and loop boundaries passed for theme {music}',flush=True)
    return dict(passed=True,cases=cases)
