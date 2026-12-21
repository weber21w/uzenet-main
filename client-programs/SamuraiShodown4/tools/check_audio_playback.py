"""Exercise music segment transitions, loop-back, and the emulator audio output."""
import json,socket,subprocess,time,os
from pathlib import Path
from emulator_api import Api
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/audio';RUN=OUT/'standalone'
sym={p[-1]:int(p[0],16) for line in (OUT/'SFA2-walk.sym').read_text().splitlines() if len(p:=line.split()) in (3,4)}
with socket.socket() as probe:
    probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
config=RUN/'config.cfg'
config.write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=1\nAudioMasterVolume=100\nSpiRamPagesMode=8\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
api=None;proc=None;report={'passed':False}
try:
    proc=subprocess.Popen([str(OUT/'cuzebox.exe'),str(RUN/'SFA2.uze')],cwd=RUN,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    for _ in range(125):
        try:api=Api(port,False);break
        except OSError:time.sleep(.2)
    assert api
    def read(name,n=1):return int.from_bytes(api.memory('SRAM',sym[name],n),'little')
    api.command(f'RUN_TO {sym["walk_presented"]//2}');api.wait()
    api.command('AUDIO_SCOPE ENABLE')
    api.command('AUDIO_DEBUG ENABLE')
    api.command('STEP_INTO')
    transitions=[]
    chunks=int(os.environ.get('SFA2_AUDIO_CHUNKS','7'))
    for i in range(chunks):
        api.frames(600)
        entry=dict(video_frames=(i+1)*600,boundaries=read('audio_boundaries',2),effects=read('audio_effects',2),cursor=read('spiram_adpcm_music_refill_pos',3),missed=read('walk_missed'),pwm=api.memory('IO',0xb3,1)[0],accumulator=read('spiram_adpcm_music_accumulator'))
        assert entry['missed']==0
        assert read('spiram_adpcm_music_active')==1
        transitions.append(entry);print(entry,flush=True)
    if chunks>=7:assert transitions[-1]['boundaries']>=5,'The full music loop was not reached'
    api.command('AUDIO_DEBUG CLEAR')
    api.command('AUDIO_SCOPE CLEAR')
    api.frames(60)
    trace=api.command('AUDIO_DEBUG READ')
    values=[e['value'] for e in trace['events']]
    assert values and min(values)<max(values),'PWM is silent'
    assert min(values)>0 and max(values)<255,'PWM clips'
    (OUT/'audio-debug.json').write_text(json.dumps(trace,indent=2))
    # Read the frontend while RUNNING: PAUSE intentionally feeds silence
    # to the audio device, whereas AUDIO_DEBUG records the AVR's PWM writes.
    api.command('AUDIO_SCOPE CLEAR')
    api.command('RESUME')
    for _ in range(8):
        time.sleep(.15)
        scope=api.command('AUDIO_SCOPE SOURCE 1024')
        if scope['max']>scope['min']:break
    api.command('PAUSE')
    assert scope['max']>scope['min'],'Frontend audio is silent while running'
    report['pwm']=dict(samples=len(values),minimum=min(values),maximum=max(values))
    report['scope']={k:v for k,v in scope.items() if k!='samples'}
    (OUT/'audio-scope.json').write_text(json.dumps(scope,indent=2))
    print('Scope summary:',{k:(v[:8] if isinstance(v,list) else v) for k,v in scope.items()},flush=True)
    report.update(passed=True,transitions=transitions,video_frames=chunks*600)
finally:
    if api:api.close()
    if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
    config.unlink(missing_ok=True)
    (OUT/'playback-checks.json').write_text(json.dumps(report,indent=2))
