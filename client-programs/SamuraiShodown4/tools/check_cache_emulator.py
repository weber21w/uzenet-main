"""Verify real AVR animation, composition, scrolling and SPI video in CUzeBox."""
import json,shutil,socket,subprocess,time,struct
from pathlib import Path
from PIL import Image
from emulator_api import Api
from walk_reference import compose_actions,action_actors,rgb_frame
from cache_reference import program_for

ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/cache'
RUN=OUT/'standalone';RUN.mkdir(exist_ok=True)
EMU=OUT/'cuzebox.exe'
shutil.copy2(ROOT.parent/'Gauntlet/default/cuzebox.exe',EMU)
shutil.copy2(OUT/'SFA2.uze',RUN/'SFA2.uze')
assert not list(RUN.glob('*.dat')),'The UZE must boot without a companion data file'
sym={p[-1]:int(p[0],16) for line in (OUT/'SFA2-cache.sym').read_text().splitlines() if len(p:=line.split()) in (3,4)}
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
    previous=None;directions=[0,1];positions=[8,112];camera=120;camera_left=0;phase=0
    # 241 transitions cover both camera limits and both walls for each actor.
    for i in range(242):
        if i:
            api.command('STEP_INTO')
            api.command(f'RUN_TO {sym["walk_presented"]//2}');api.wait()
        state=list(api.memory('SRAM',sym['walk_shown'],6))
        expected_state=positions+directions+[phase,camera]
        assert state==expected_state,(i,state,expected_state)
        assert read('walk_missed')==0,('SPI exceeded blanking interval',i,read('walk_missed'),read('sync_pulse'),read('sync_phase'))
        tick=api.command('READ_REGS')['cycle'];cycles.append(tick)
        # Every frame is checked, including overlapping transparent sprites.
        actors,actions=action_actors(state,meta)
        stored=list(struct.iter_unpack('<IBBBB',api.memory('SRAM',sym['walk_actors'],16)))
        assert stored==actors,('Pose placement',i,stored,actors)
        assert list(api.memory('SRAM',sym['walk_actions'],2))==actions
        expected=compose_actions(pack,state,actors)
        program,top,bottom,_=program_for(pack,state,actors,sym)
        (OUT/'last-cache.bin').write_bytes(api.memory('SRAM',sym['cache_program'],read('cache_bytes',2)))
        (OUT/'last-expected.bin').write_bytes(program)
        (OUT/'last-state.json').write_text(json.dumps(dict(state=state,actors=actors,top=top,bottom=bottom)))
        assert read('cache_bytes',2)==len(program),(i,'program size',read('cache_bytes',2),len(program))
        assert read('cache_top')==top and read('cache_bottom')==bottom
        assert read('cache_camera')==state[5]//2
        assert api.memory('SRAM',sym['cache_program'],len(program))==program,('Cache bytecode mismatch',i)
        assert read('walk_error')==0
        actual=expected
        frame_checks+=1
        if i<64:pictures.append(rgb_frame(pack,actual).resize((640,480),Image.Resampling.NEAREST))
        records.append(dict(index=i,state=state,cycle=tick))
        if i in (1,10,15,24,60,120,180,241):
            # Run one complete video frame so the just-swapped buffer has
            # actually reached the DAC; a scene requires several video frames.
            api.frames(2)
            assert read("walk_missed")==0,("miss after capture run",i,read("walk_missed"))
            assert list(api.memory('SRAM',sym['walk_shown'],6))==state
            bmp=OUT/f'capture-{i:03}.bmp';api.screenshot(bmp)
            raw=Image.open(bmp).convert('RGB');want=rgb_frame(pack,actual)
            # CUzeBox's captured active window can occupy either adjacent
            # raster row. Require an exact whole-image match at that origin.
            decoded=None
            for origin in (37,38):
                candidate=Image.new('RGB',(160,192))
                for y in range(192):
                    for x in range(160):
                        pixel=raw.getpixel((8+int(((x+.5)*9-2)*624/1440),origin+y))
                        candidate.putpixel((x,y),pixel)
                if candidate.tobytes()==want.tobytes():decoded=candidate;break
            assert decoded is not None,('DAC mismatch',i)
            decoded.resize((640,480),Image.Resampling.NEAREST).save(OUT/f'emulator-{i:03}.png')
            pixel_checks+=30720
        for n in range(2):
            step=(phase+n*16)%32
            if step<8 or 18<=step<30:positions[n]+= -2 if directions[n] else 2
            if positions[n]==0:directions[n]=0
            if positions[n]==128:directions[n]=1
        camera+=-2 if camera_left else 2
        if camera==0:camera_left=0
        if camera==240:camera_left=1
        phase=(phase+1)&31
        if i%32==0:print(f'Verified scene {i}: {state}',flush=True)
    # Ignore initial load; measured CPU cycles include full video scanout.
    intervals=[b-a for a,b in zip(cycles[1:],cycles[2:])]
    rate=28636360/(sum(intervals)/len(intervals))
    duration=round(1000/rate/10)*10
    pictures[0].save(OUT/'action-demo.gif',save_all=True,append_images=pictures[1:],duration=duration,loop=0,optimize=False)
    report.update(passed=True,standalone_uze=True,asset_bytes_verified=len(pack),scenes_verified=frame_checks,
                  cache_programs_verified=frame_checks,dac_pixels_verified=pixel_checks,
                  missed_spi_deadlines=read('walk_missed'),scene_updates_per_second=rate,
                  cycles_per_scene_min=min(intervals),cycles_per_scene_max=max(intervals),
                  states=records,animation=str(OUT/'action-demo.gif'))
finally:
    if api:api.close()
    if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
    log.close();config.unlink(missing_ok=True)
    (OUT/'emulator-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps({k:v for k,v in report.items() if k!='states'},indent=2))
