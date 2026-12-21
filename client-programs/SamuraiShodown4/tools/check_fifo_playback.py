"""Exercise music segment transitions, loop-back, and the emulator audio output."""
import json,socket,subprocess,time,os,shutil
from pathlib import Path
from emulator_api import Api
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/audio-fifo';RUN=OUT/'playback'
RUN.mkdir(exist_ok=True)
shutil.copy2(OUT/'SFA2.uze',RUN/'SFA2.uze')
pack=(OUT/'WALK.DAT').read_bytes()
meta=json.loads((OUT/'assets.json').read_text())
sym={p[-1]:int(p[0],16) for line in (OUT/'SFA2-walk.sym').read_text().splitlines() if len(p:=line.split()) in (3,4)}
with socket.socket() as probe:
    probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
config=RUN/'config.cfg'
config.write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter={os.environ.get("SFA2_AUDIO_LIMITER","1")}\nAudioMasterVolume=100\nSpiRamPagesMode=8\n')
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
    api.command(f'WRITE_MEM SRAM {sym["audio_sfx_auto"]&4095} 1') # explicitly enable audition for stress testing
    api.command('AUDIO_SCOPE ENABLE')
    api.command('AUDIO_DEBUG ENABLE')
    api.command('STEP_INTO')
    transitions=[]
    clip_count=len(meta.get('audio_sfx_clips',[]))
    chunks=int(os.environ.get('SFA2_AUDIO_CHUNKS','9'))
    for i in range(chunks):
        api.frames(600)
        entry=dict(video_frames=(i+1)*600,boundaries=read('audio_boundaries',2),effects=read('audio_effects',2),cursor=read('music_pos',4),missed=read('walk_missed'),music_underruns=read('audio_music_underruns'),sfx_underruns=read('audio_sfx_underruns'),played_mask=read('audio_sfx_played',4)|(read('audio_sfx_played_hi',4)<<32),last_clip=read('audio_sfx_last'),pwm=api.memory('IO',0xb3,1)[0],accumulator=read('spiram_adpcm_music_accumulator'))
        assert entry['missed']==entry['music_underruns']==entry['sfx_underruns']==0,entry
        assert read('spiram_adpcm_music_active')==1
        # Compare every queued byte against the packed source while paused.
        # Skip only a music queue spanning two independently encoded segments.
        for lane,size,pos in [('music',256,entry['cursor']),('sfx',128,read('sfx_pos',4))]:
            head=read('audio_'+lane+'_head');tail=read('audio_'+lane+'_tail')
            count=(head-tail)&(size-1)
            base=meta['audio_segments'][read('producer_segment')]['offset'] if lane=='music' else meta['audio_sfx_clips'][read('audio_sfx_last')]['offset']
            if pos-count>=base:
                ring=api.memory('SRAM',sym['audio_'+lane+'_ring'],size)
                queued=bytes(ring[(tail+j)&(size-1)] for j in range(count))
                assert queued==pack[pos-count:pos],(lane,'compressed FIFO differs from source')
        transitions.append(entry);print(entry,flush=True)
    if chunks>=7:
        assert transitions[-1]['boundaries']>=5,'The full music loop was not reached'
        assert transitions[-1]['played_mask']==(1<<min(clip_count,64))-1,'First 64 SFX audit bits incomplete'
        assert transitions[-1]['effects']>=clip_count,'Automatic audition did not traverse every clip'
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

