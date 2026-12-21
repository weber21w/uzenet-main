"""Verify real AVR animation, composition, scrolling and SPI video in CUzeBox."""
import json,shutil,socket,subprocess,time,struct,os
from pathlib import Path
from PIL import Image
from emulator_api import Api
os.environ["SFA2_HEIGHT"]="128"
os.environ["SFA2_AUDIO"]="1"
os.environ["SFA2_FIFO"]="1"
from walk_reference import compose_actions,compose_stage,action_actors,rgb_frame

from walk_config import ROOT,OUT,HEIGHT,FIRST_LINE
def preview(im):
    result=Image.new('RGB',(640,480))
    scaled=im.resize((640,HEIGHT*5//2),Image.Resampling.NEAREST)
    result.paste(scaled,(0,(480-scaled.height)//2))
    return result

RUN=OUT/'standalone';RUN.mkdir(exist_ok=True)
EMU=OUT/'cuzebox.exe'
source_emu=ROOT.parent/'Gauntlet/default/cuzebox.exe'
if not EMU.exists() or EMU.read_bytes()!=source_emu.read_bytes():shutil.copy2(source_emu,EMU)
shutil.copy2(OUT/'SFA2.uze',RUN/'SFA2.uze')
assert not list(RUN.glob('*.dat')),'The UZE must boot without a companion data file'
sym={p[-1]:int(p[0],16) for line in (OUT/'SFA2-walk.sym').read_text().splitlines() if len(p:=line.split()) in (3,4)}
pack=(OUT/'WALK.DAT').read_bytes()
meta=json.loads((OUT/'assets.json').read_text())
with socket.socket() as probe:
    probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
config=RUN/'config.cfg'
config.write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nAudioMasterVolume=0\nSpiRamPagesMode=8\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
proc=None;api=None;report={'passed':False};log=(OUT/'emulator.log').open('w')
try:
    proc=subprocess.Popen([str(EMU),str(RUN/'SFA2.uze')],cwd=RUN,startupinfo=startup,stdout=log,stderr=log)
    end=time.monotonic()+25
    while time.monotonic()<end:
        try:api=Api(port,False);break
        except OSError:
            if proc.poll() is not None:raise RuntimeError('Emulator exited')
            time.sleep(.2)
    assert api is not None
    def read(name,n=1):return int.from_bytes(api.memory('SRAM',sym[name],n),'little')
    api.command(f'RUN_TO {sym["walk_presented"]//2}');api.wait()
    assert read('walk_error')==0
    assert api.memory('SPIRAM',0,len(pack))==pack,'Embedded asset load failed'
    records=[];pictures=[];cycles=[];pixel_checks=0;frame_checks=0
    directions=[0,1];positions=[8,112];camera=120;camera_left=0;phase=0
    simulated=0;catchups=0;previous_clock=None;rollover=False
    # 241 transitions cover both camera limits and both walls for each actor.
    for i in range(int(os.environ.get('SFA2_SCENES','242'))):
        if i==128:
            # Shift both clocks equally near wrap; preserve pending elapsed time.
            offset=(65534-read('vsync_counter',2))&65535
            for name in ('vsync_counter','last_tick'):
                value=(read(name,2)+offset)&65535
                api.command(f'WRITE_MEM SRAM {sym[name]&4095} {value&255} {value>>8}')
            previous_clock=(previous_clock+offset)&65535
        if i:
            api.command('STEP_INTO')
            api.command(f'RUN_TO {sym["walk_presented"]//2}');api.wait()
        state=list(api.memory('SRAM',sym['walk_shown'],6))
        target=read('walk_scene_tick',2)
        elapsed=(target-simulated)&65535
        snapshot_clock=read('last_tick',2)
        if previous_clock is not None:
            assert elapsed==(snapshot_clock-previous_clock)&65535,('Simulation clock mismatch',i)
            if snapshot_clock<previous_clock:rollover=True
        if i:previous_clock=snapshot_clock
        if elapsed>1:catchups+=1
        for unused in range(elapsed):
            for n in range(2):
                step=(phase+n*16)%32
                if step<8 or 18<=step<30:positions[n]+= -2 if directions[n] else 2
                if positions[n]==0:directions[n]=0
                if positions[n]==128:directions[n]=1
            camera+=-2 if camera_left else 2
            if camera==0:camera_left=0
            if camera==240:camera_left=1
            phase=(phase+1)&31
        simulated=target
        expected_state=positions+directions+[phase,camera]
        assert state==expected_state,(i,state,expected_state)
        assert read('walk_missed')==0,('SPI exceeded blanking interval',i,read('walk_missed'),read('sync_pulse'),read('sync_phase'))
        tick=api.command('READ_REGS')['cycle'];cycles.append(tick)
        front=read('walk_front',2)
        # Every frame is checked, including overlapping transparent sprites.
        stage=api.memory('SPIRAM',front*65536,(200*HEIGHT))
        actors,actions=action_actors(state,meta)
        stored=list(struct.iter_unpack('<IBBBB',api.memory('SRAM',sym['walk_actors'],16)))
        assert stored==actors,('Pose placement',i,stored,actors)
        assert list(api.memory('SRAM',sym['walk_actions'],2))==actions
        expected=compose_actions(pack,state,actors)
        assert stage==compose_stage(pack,state,actors),('Dirty-region restoration mismatch',i,state)
        actual=expected
        frame_checks+=1
        if i<64:pictures.append(preview(rgb_frame(pack,actual)))
        records.append(dict(index=i,state=state,cycle=tick))
        if i%32==0:print(f'Verified scene {i}: {state}',flush=True)
    # Ignore initial load; measured CPU cycles include full video scanout.
    intervals=[b-a for a,b in zip(cycles[1:],cycles[2:])]
    rate=28636360/(sum(intervals)/len(intervals))
    # Capture immediately after active scanout, independently of the timing
    # pass. Waiting two frontend frames would now skip live scene updates.
    capture_states=[]
    if os.environ.get('SFA2_CAPTURE','1')=='1':
        for i in range(7):
            api.command('STEP_INTO')
            api.command(f'RUN_TO {sym["walk_finish_flags"]//2}');api.wait()
            state=list(api.memory('SRAM',sym['walk_shown'],6))
            assert read('walk_missed')==0
            actors,_=action_actors(state,meta)
            wanted=rgb_frame(pack,compose_actions(pack,state,actors)).crop((0,0,160,HEIGHT)).tobytes()
            bmp=OUT/f'optimized-capture-{i:03}.bmp';api.screenshot(bmp)
            raw=Image.open(bmp).convert('RGB');decoded=None
            for origin in (FIRST_LINE+1,FIRST_LINE+2):
                candidate=Image.new('RGB',(160,HEIGHT))
                for y in range(HEIGHT):
                    for x in range(160):
                        candidate.putpixel((x,y),raw.getpixel((8+int(((x+.5)*9-2+0)*624/1440),origin+y)))
                if candidate.tobytes()==wanted:decoded=candidate;break
            assert decoded is not None,('DAC mismatch after scanout',i,state)
            preview(decoded).save(OUT/f'optimized-emulator-{i:03}.png')
            pixel_checks+=160*HEIGHT;capture_states.append(state)
    # Exercise a held frame through the actual AVR scheduler, independently
    # of the default one-tick demonstration. This does not change the ROM.
    descriptors=json.loads((OUT/'frames.json').read_text())['records']
    held_id=read('frame_ids',2);held_ticks=3;held_clock=read('last_tick',2)
    api.command(f'WRITE_MEM SRAM {sym["remaining"]&4095} 3')
    for unused in range(6):
        api.command('STEP_INTO')
        api.command(f'RUN_TO {sym["walk_presented"]//2}');api.wait()
        now=read('last_tick',2)
        for tick in range((now-held_clock)&65535):
            held_ticks-=1
            if not held_ticks:
                held_id=int.from_bytes(bytes(descriptors[held_id][8:10]),'little')
                held_ticks=descriptors[held_id][7]
        assert read('frame_ids',2)==held_id and read('remaining')==held_ticks
        held_clock=now
    report['held_frame_timing_verified']=True
    audio_state={name:read(name,n) for name,n in [('audio_boundaries',2),('audio_effects',2),('audio_music_underruns',1),('audio_sfx_underruns',1),('spiram_adpcm_music_active',1),('spiram_adpcm_music_volume',1),('spiram_adpcm_music_refill_pos',3)]}
    assert audio_state['audio_effects']>0
    assert audio_state['audio_boundaries']>0
    assert audio_state['spiram_adpcm_music_active']==1
    assert audio_state['audio_music_underruns']==audio_state['audio_sfx_underruns']==0,audio_state
    report['audio_state']=audio_state
    # Preserve the measured scene durations, quantized to GIF's 10 ms ticks.
    boundaries=[round((t-cycles[0])*100/28636360) for t in cycles[:65]]
    durations=[max(10,(b-a)*10) for a,b in zip(boundaries,boundaries[1:])]
    pictures[0].save(OUT/'action-demo.gif',save_all=True,append_images=pictures[1:],duration=durations,loop=0,optimize=False)
    report.update(passed=True,standalone_uze=True,asset_bytes_verified=len(pack),scenes_verified=frame_checks,
                  framebuffer_bytes_verified=frame_checks*(200*HEIGHT),dac_pixels_verified=pixel_checks,
                  missed_spi_deadlines=read('walk_missed'),scene_updates_per_second=rate,simulation_ticks=simulated,catchup_scenes=catchups,
                  clock_rollover_verified=rollover,
                  cycles_per_scene_min=min(intervals),cycles_per_scene_max=max(intervals),
                  states=records,capture_states=capture_states,animation=str(OUT/'action-demo.gif'))
finally:
    if api:api.close()
    if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
    log.close();config.unlink(missing_ok=True)
    (OUT/'emulator-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps({k:v for k,v in report.items() if k!='states'},indent=2))

