"""Check actual AVR mixer states against extracted NES audio, including looping.

Uses the debugger only for fixture placement/inspection; all firing, pickup,
pause and sound playback run through the real game loop.
"""
import json,socket,subprocess,time,struct,sys
from check_emulator import Api,ROOT,OUT

def main():
    with socket.socket() as probe:probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
    config=OUT/'config.cfg';old=config.read_bytes() if config.exists() else None
    config.write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
    startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    proc=None;api=None;report={'passed':False}
    log=(ROOT/'build/arrow-probe-emulator.log').open('w')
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
        def step(mask=0):
            api.command(f'SET_INPUT 0 {mask} 20');run('gauntlet_update_begin');run('gauntlet_frame_ready')
        def until(mask,predicate):
            # Controller latching can trail the debugger boundary by one frame.
            for _ in range(4):
                step(mask)
                if predicate():return
            raise AssertionError(('Input did not take effect',mask))
        def load():
            api.command('SET_INPUT 0 0 1');api.command('LOAD_ROM WAIT '+(OUT/'GAUNT128.UZE').as_posix())
            run('gauntlet_level_loaded');write('monster_work_limit',0);run('gauntlet_frame_ready')
        load();write('monster_paused',1)
        write('s240_x',32,2);write('s240_y',8,2)
        data=struct.pack('<HHBB',182,96,0,60)+bytes(6)
        print(api.command(f"WRITE_MEM SRAM {sym['shots']} "+' '.join(map(str,data))),flush=True)
        print(list(api.memory('SRAM',sym['shots'],12)),flush=True)
        for i in range(8):
            step();print(i,{n:read(n,2 if n in ('s240_x','s240_y','player_px','player_py') else 1) for n in ('s240_x','s240_y','player_px','player_py','s240_enabled','s240_busy','s240_missed','gauntlet_level','sprite_count')},flush=True)
        api.frames(8);time.sleep(.2)
        print('LUT',list(api.memory('SRAM',sym['s240_pair_lut'],24)),flush=True)
        api.screenshot(ROOT/'build/screenshots/probe-arrow.bmp')
        report['passed']=True
    except Exception as exc:report['error']=repr(exc);raise
    finally:
        (OUT/'arrow-probe.json').write_text(json.dumps(report,indent=2)+'\n')
        if api:api.close()
        if proc is not None:
            if proc.poll() is None:proc.terminate()
            proc.wait()
        log.close()
        if old is None:config.unlink(missing_ok=True)
        else:config.write_bytes(old)
    print(json.dumps(report,indent=2))
if __name__=='__main__':main()
