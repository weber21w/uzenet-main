"""Check exit entry, fractional coordinates, whirl timing and next-level loading."""
import json,socket,subprocess,time,struct,sys,shutil,hashlib
from check_emulator import Api,ROOT,OUT as SOURCE
OUT=ROOT/'build/exit-check'
OUT.mkdir(parents=True,exist_ok=True)
for pattern in ('*.exe','*.dll','GAUNT128.UZE','Gauntlet.sym','LVL*.DAT','*.json','MUS*.DAT','SPEECH.DAT','GUI.DAT','HEROES.DAT','PAUSE.DAT','ROUTES.DAT'):
    for f in SOURCE.glob(pattern):shutil.copy2(f,OUT/f.name)

def main():
    with socket.socket() as probe:probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
    config=OUT/'config.cfg';old=config.read_bytes() if config.exists() else None
    config.write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
    startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    proc=None;api=None;report={'passed':False,'binary_sha256':hashlib.sha256((OUT/'GAUNT128.UZE').read_bytes()).hexdigest()}
    log=(ROOT/'build/exit-check/emulator.log').open('w')
    try:
        proc=subprocess.Popen([str(OUT/'cuzebox.exe'),str(OUT/'GAUNT128.UZE')],cwd=OUT,startupinfo=startup,stdout=log,stderr=log)
        end=time.monotonic()+30
        while time.monotonic()<end:
            try:api=Api(port);break
            except OSError:time.sleep(.2)
        assert api is not None
        sym={v[2]:int(v[0],16)&4095 if v[1].lower() in ('b','d') else int(v[0],16) for line in (OUT/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
        def read(name,n=1):return int.from_bytes(api.memory('SRAM',sym[name],n),'little')
        def write(name,value,n=1):api.command(f'WRITE_MEM SRAM {sym[name]} '+' '.join(map(str,value.to_bytes(n,'little'))))
        def run(label):api.command(f'RUN_TO {sym[label]//2}');api.wait()
        def load():
            api.command('SET_INPUT 0 0 1');api.command('LOAD_ROM WAIT '+(OUT/'GAUNT128.UZE').as_posix())
            run('gauntlet_level_loaded');write('monster_work_limit',0);run('gauntlet_frame_ready')
        def setmem(region,address,data):
            for i in range(0,len(data),128):api.command(f'WRITE_MEM {region} {address+i} '+' '.join(map(str,data[i:i+128])))
        def place(px,py):
            write('player_px',px,2);write('player_py',py,2);write('player_x',px//8);write('player_y',py//8)
            write('s240_x',max(0,min(272,px-112)),2);write('s240_y',max(0,min(288,py-88)),2)
        def position():return read('player_px',2),read('player_py',2)
        meta=json.loads((OUT/'level1.json').read_text());off=meta['regions'];pack=(OUT/'LVL000.DAT').read_bytes()
        obj=next(o for o in meta['objects'] if o['kind']==16)
        cases=0
        for kind in (16,17):
            for hero in range(4):
                for fx in (0,1):
                    for fy in (0,1):
                        load();write('player_class',hero)
                        setmem('SPIRAM',off['LEVEL_OBJECT_KIND']+obj['slot'],bytes([kind]))
                        setmem('SPIRAM',off['LEVEL_OBJECT_STATE']+obj['slot'],bytes([132]))
                        place(obj['x']*8-8+fx,obj['y']*8+fy)
                        write('player_health',777,2);write('player_keys',3);write('player_bombs',2);write('player_treasure',19,2)
                        run('MonstersTick');api.command('WRITE_REG R24 128');api.command('WRITE_REG R25 0');run('gauntlet_frame_ready')
                        assert position()==(obj['x']*8+fx,obj['y']*8+fy),(kind,hero,fx,fy,position())
                        assert read('player_transition')==60 and read('player_exit')==1 and read('game_sfx')==0x22
                        assert read('exit_next')==(1 if kind==16 else 4)
                        cases+=1
            # Test the whole whirl, route screen and SD loader for each kind.
            api.command('SET_INPUT 0 0 1');poses={read('player_pose')}
            for n in range(29):
                api.command('STEP_INTO');run('MonstersTick');api.command('WRITE_REG R24 0');api.command('WRITE_REG R25 0');run('gauntlet_frame_ready')
                assert read('player_transition')==58-2*n
                assert read('gauntlet_level_request')==255 and read('player_health',2)==777
                poses.add(read('player_pose'))
            assert len(poses)==8,poses
            api.command('STEP_INTO');run('gauntlet_route_ready')
            api.command('SET_INPUT 0 256 5');run('gauntlet_level_loaded');run('MonstersTick')
            assert read('gauntlet_level')==(1 if kind==16 else 4)
            assert (read('player_health',2),read('player_keys'),read('player_bombs'),read('player_treasure',2))==(777,3,2,19)
            assert position()==tuple(v*8 for v in json.loads((OUT/f"level{read('gauntlet_level')+1}.json").read_text())['player_start'])
        report.update(passed=True,entry_cases=cases,all_whirl_directions=8,normal_destination=2,secret_destination=5,missed_frames=read('s240_missed'))
        assert not read('s240_missed') and not read('s240_error')
    except Exception as exc:report['error']=repr(exc);raise
    finally:
        (OUT/'report.json').write_text(json.dumps(report,indent=2)+'\n')
        if api:api.close()
        if proc is not None:
            if proc.poll() is None:proc.terminate()
            proc.wait()
        log.close()
        if old is None:config.unlink(missing_ok=True)
        else:config.write_bytes(old)
    print(json.dumps(report,indent=2))
if __name__=='__main__':main()
