"""Frame-by-frame dialogue/music regression in an isolated beach fixture.

Use the native room asset as the starting scene, skipping the walking route.
The normal title/file path and native owl/sword interactions still execute.
"""
import json,os,subprocess,time
from emulator_test import Api,ROOT
from paths import emulator_command
from make_support import pack_beach_fixture
from tempfile import TemporaryDirectory
from pathlib import Path
from test_scanout import symbols
from check_link import free_port

def main():
    out=ROOT/'default/dialogue-test';out.mkdir(exist_ok=True)
    source=ROOT/'default/combat';s=symbols('combat');port=free_port()
    fixture=TemporaryDirectory(prefix='ladx-dialogue-')
    folder=Path(fixture.name)
    rom=folder/'LINKAWAK.UZE'
    pack_beach_fixture(source,rom)
    (folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\nSpiRamPagesMode=3\nRenderPath=3\nFrameMerge=0\n')
    startup=None
    if os.name=='nt':
        startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    report={'passed':False,'frames':0};api=None
    with open(out/'emulator.log','w') as log:
        proc=subprocess.Popen(emulator_command(rom),cwd=folder,startupinfo=startup,stdout=log,stderr=log)
        try:
            deadline=time.monotonic()+30
            while api is None:
                try:api=Api(port,pad8='ReadButtons8' in symbols('combat'))
                except OSError:
                    if time.monotonic()>deadline:raise
                    time.sleep(.1)
            api.command('LOAD_ROM WAIT '+rom.as_posix());api.wait_adventure(s)
            def read(n,k=1):return int.from_bytes(api.memory('SRAM',s[n],k),'little')
            def write(n,values):api.command(f'WRITE_MEM SRAM {s[n]} '+' '.join(map(str,values)))
            def frames(n):
                for _ in range(n):
                    api.frames(1);report['frames']+=1
                    state={n:read(n) for n in ('live_enabled','live_missed','live_error','live_busy','dialogue','dialogue_page','opening_music','music_running')}
                    assert state['live_enabled'] and not state['live_missed'] and not state['live_error'],state
                    assert not read('music_underruns',2)
            def press(mask):api.command(f'SET_INPUT 0 {mask} 2');frames(6)
            api.command('SET_INPUT 0 8 2');api.frames(120)
            write('created',[1]);write('opening_done',[1]);write('shields',[1])
            api.command('SET_INPUT 0 256 2');api.frames(180)
            assert read('screen')==4 and not read('live_error')
            for _ in range(100):
                if read('live_enabled'):break
                api.frames(10)
            assert read('live_enabled'),'Starting fixture did not finish loading'
            api.frames(120)
            write('opening_room',[1]);write('world_room',[0xf2]);write('actors',[56,52,0,6,0,0]);write('entity_count',[0])
            frames(100);assert read('dialogue')==7
            def close():
                for _ in range(60):
                    if not read('dialogue'):break
                    press(256)
                assert not read('dialogue')
                frames(180) # Include the entire replacement-track load.
            close();assert read('owl_seen')&1
            write('actors',[80,70,0,6,0,0])
            frames(150)
            assert read('dialogue')==8
            close();assert read('swords')&1 and read('opening_music')==5
            api.screenshot(out/'sword.bmp')
            report.update(passed=True,owl=True,sword=True,music_underruns=read('music_underruns',2),missed_frames=read('live_missed'))
        except Exception as exc:
            report['error']=repr(exc)
            raise
        finally:
            (out/'results.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))
            if api:api.close()
            if proc.poll() is None:proc.terminate()
            proc.wait(timeout=10)
            fixture.cleanup()

if __name__=='__main__':main()
