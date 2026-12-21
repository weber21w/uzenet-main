"""Exercise music segment transitions, loop-back, and the emulator audio output."""
import struct,json,socket,subprocess,time,os,shutil
from pathlib import Path
from emulator_api import Api
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/audio-fifo';RUN=OUT/'game-voices'
RUN.mkdir(exist_ok=True)
shutil.copy2(OUT/'SFA2.uze',RUN/'SFA2.uze')
pack=(OUT/'WALK.DAT').read_bytes()
meta=json.loads((OUT/'assets.json').read_text())
sym={p[-1]:int(p[0],16) for line in (OUT/'SFA2-walk.sym').read_text().splitlines() if len(p:=line.split()) in (3,4)}
with socket.socket() as probe:
    probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
config=RUN/'config.cfg'
config.write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nAudioMasterVolume=100\nSpiRamPagesMode=8\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
api=None;proc=None;report={'passed':False}
try:
    proc=subprocess.Popen([str(OUT/'cuzebox.exe'),str(RUN/'SFA2.uze')],cwd=RUN,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    for _ in range(125):
        try:api=Api(port,False);break
        except OSError:time.sleep(.2)
    assert api;api.combat_boot(sym)
    def read(name,n=1):return int.from_bytes(api.memory('SRAM',sym[name],n),'little')
    api.command(f'RUN_TO {sym["walk_presented"]//2}');api.wait()
    events=meta['audio_voice_events'];rows=meta['audio_voice_ids']
    address=meta['audio_voice_offset']
    assert pack[address:address+len(events)*len(rows)]==bytes(sum(rows,[]))
    def write(name,value,offset=0):api.command(f'WRITE_MEM SRAM {(sym[name]+offset)&4095} {value}')
    def inject(c,event):
        api.command(f'RUN_TO {sym["AudioGameEvents"]//2}');api.wait()
        write('game',255,26)
        write('game_voice',255);write('game_voice',255,1)
        write('game_voice',event,c)
        api.command('STEP_INTO')
        api.frames(3)
    results=[]
    for c in range(len(rows)):
        write('game_player',c)
        d=meta['fighter_registry'][c]
        selected=struct.pack('<HIHHHIBB',d[0],d[1],d[3],d[4],d[5],d[6],d[9],d[10])
        api.command(f'WRITE_MEM SRAM {(sym["walk_cache"]+200)&4095} '+' '.join(map(str,selected)))
        for event,clip in enumerate(rows[c]):
            write('game',255,26);api.frames(140)
            assert not read('spiram_adpcm_sfx_active')
            before=read('audio_effects',2)
            inject(0,event)
            if clip==255:
                assert read('audio_effects',2)==before
                continue
            assert read('audio_sfx_last')==clip,(c,event,read('audio_sfx_last'))
            assert read('audio_effects',2)==before+1
            assert not read('walk_missed') and not read('audio_sfx_underruns') and not read('audio_music_underruns')
            results.append(dict(fighter=c,event=events[event],clip=clip))
    write('game',255,26);api.frames(140)
    write('game_opponent',0)
    before=read('audio_effects',2);inject(1,events.index('throw_escape'))
    assert read('audio_effects',2)==before # Ken has no identified throw-escape clip
    write('game',255,26);api.frames(140)
    api.command(f'RUN_TO {sym["AudioGameEvents"]//2}');api.wait()
    write('game_meter_event',1);write('game_voice',255);write('game_voice',255,1)
    api.command('STEP_INTO');api.frames(3)
    level=next(c['id'] for c in meta['audio_sfx_clips'] if c['fighter']=='Misc' and c['source'].endswith('/super_level.wav'))
    assert read('audio_sfx_last')==level
    results.append(dict(event='meter_level',clip=level))
    assert not read('walk_missed') and not read('audio_sfx_underruns')
    import hashlib
    report.update(passed=True,rom_sha256=hashlib.sha256((OUT/'SFA2.uze').read_bytes()).hexdigest(),events=results,unmapped_ignored=True)
    print('PASS:',len(results),'gameplay voice mappings; no audio/SPI underruns')
finally:
    if api:api.close()
    if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
    config.unlink(missing_ok=True)
    (OUT/'game-voice-playback-checks.json').write_text(json.dumps(report,indent=2))

