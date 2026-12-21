"""Historical standalone SFX-test UI, not production gameplay controls.

Use check_production_controls_avr.py for current SELECT/attack behavior.
"""
import json, math, shutil, socket, subprocess, time
from pathlib import Path
from emulator_api import Api
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/audio-fifo';RUN=OUT/'controls'
meta=json.loads((OUT/'assets.json').read_text())
sym={p[-1]:int(p[0],16) for line in (OUT/'SFA2-walk.sym').read_text().splitlines() if len(p:=line.split()) in (3,4)}
if 'audio_music_muted' not in sym:
    raise SystemExit('Standalone SFX-test controls are absent in production. Use tools/check_production_controls_avr.py.')
RUN.mkdir(exist_ok=True);shutil.copy2(OUT/'SFA2.uze',RUN/'SFA2.uze')
with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
config=RUN/'config.cfg';config.write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\nSpiRamPagesMode=8\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
api=None;proc=None;report={'passed':False}
try:
    proc=subprocess.Popen([str(OUT/'cuzebox.exe'),str(RUN/'SFA2.uze')],cwd=RUN,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    for _ in range(125):
        try:api=Api(port,False);break
        except OSError:time.sleep(.2)
    assert api
    def read(name,n=1):return int.from_bytes(api.memory('SRAM',sym[name],n),'little')
    def press(mask):
        api.command(f'SET_INPUT 0 {mask} 5');api.frames(5)
        api.command('SET_INPUT 0 0 5');api.frames(5)
    api.command(f'RUN_TO {sym["walk_presented"]//2}');api.wait();api.command('STEP_INTO');api.frames(5)
    assert read('audio_sfx_last')==0
    press(8);assert read('audio_sfx_auto')==0
    api.frames(120)
    press(64);assert read('audio_sfx_selected')==27 and read('audio_sfx_last')==27
    press(128);assert read('audio_sfx_selected')==0 and read('audio_sfx_request')==0
    api.frames(120);assert read('audio_sfx_last')==0 and read('audio_sfx_request')==255
    count=read('audio_effects',2)
    api.command('SET_INPUT 0 256 30');api.frames(30)
    assert read('audio_effects',2)==count+1,'Held A retriggered'
    api.command('SET_INPUT 0 0 5');api.frames(100)
    press(4);assert read('audio_music_muted')==1 and read('spiram_adpcm_music_volume')==0
    assert api.memory('IO',0xb3,1)[0]==128,'Muted music with idle SFX is not centered'
    press(4);assert read('spiram_adpcm_music_volume')==192
    clips=[]
    for clip in meta['audio_sfx_clips']:
        before=read('audio_effects',2)
        api.command(f'WRITE_MEM SRAM {sym["audio_sfx_request"]&4095} {clip["id"]}')
        api.frames(4)
        assert read('audio_effects',2)==before+1 and read('audio_sfx_last')==clip['id']
        assert read('spiram_adpcm_sfx_active')==1
        api.frames(math.ceil(clip['seconds']*61)+12)
        assert read('spiram_adpcm_sfx_active')==read('spiram_adpcm_sfx_pending')==0,clip['name']
        assert read('sfx_left',2)==0,clip['name']
        assert read('audio_sfx_head')==read('audio_sfx_tail'),clip['name']
        clips.append(clip['name'])
    before=read('audio_effects',2)
    api.command(f'WRITE_MEM SRAM {sym["audio_sfx_request"]&4095} 254');api.frames(5)
    assert read('audio_effects',2)==before and read('audio_sfx_request')==255
    press(8);assert read('audio_sfx_auto')==1
    assert read('audio_sfx_played',4)==(1<<len(clips))-1
    for name in ['walk_missed','audio_music_underruns','audio_sfx_underruns']:assert read(name)==0,(name,read(name))
    report.update(passed=True,clips_completed=clips,selection_wrap=True,queued_playback=True,held_button_single_trigger=True,music_mute=True,invalid_id_rejected=True,missed_deadlines=0,underruns=0)
finally:
    if api:api.close()
    if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
    config.unlink(missing_ok=True)
    (OUT/'sfx-controls-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
