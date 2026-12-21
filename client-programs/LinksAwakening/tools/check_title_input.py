"""Boot/input regression: no Uzebus probes until the player opts in.

SET_INPUT alone missed CUzeBox's automatic host-keyboard capture. Profile
the actual AVR probe routine as well as traversing the normal menu path.
"""
import hashlib,json,os,shutil,subprocess,time
from emulator_test import Api,ROOT
from test_scanout import symbols
from check_link import free_port

def main():
    out=ROOT/'default/title-input-test';out.mkdir(exist_ok=True)
    src=ROOT/'default';sym=symbols('combat');port=free_port()
    for path in [src/'LINKAWAK.UZE',* (src/'combat').glob('*.DAT'),* (src/'combat').glob('*.GBR')]:
        shutil.copy2(path,out/path.name)
    # This isolated fixture exercises empty-slot creation on every run.
    # Never touch the user's EEPROM in default/.
    (out/'eeprom.bin').write_bytes(bytes([255])*2048)
    (out/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\nSpiRamPagesMode=3\n')
    startup=None
    if os.name=='nt':
        startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    report={'passed':False,'rom_sha256':hashlib.sha256((out/'LINKAWAK.UZE').read_bytes()).hexdigest()};api=None
    with open(out/'emulator.log','w') as log:
        proc=subprocess.Popen([str(src/'cuzebox.exe'),str(out/'LINKAWAK.UZE')],cwd=out,startupinfo=startup,stdout=log,stderr=log)
        try:
            deadline=time.monotonic()+30
            while api is None:
                try:api=Api(port,pad8='ReadButtons8' in symbols('combat'))
                except OSError:
                    if time.monotonic()>deadline:raise
                    time.sleep(.1)
            api.command('LOAD_ROM WAIT '+(out/'LINKAWAK.UZE').as_posix())
            api.command('PROFILE CLEAR');api.command('PROFILE ON');api.frames(180)
            def read(n):return api.memory('SRAM',sym[n],1)[0]
            def ready():
                for _ in range(40):
                    if read('live_enabled'):return
                    assert not read('live_error')
                    api.frames(30)
                raise AssertionError('Title initialization timed out')
            def press(mask):
                api.command(f'SET_INPUT 0 {mask} 2');api.frames(150)
                assert not read('live_error') and read('live_enabled')
            ready()
            assert read('screen')==0 and not read('chat_keyboard')
            press(32);assert read('title_mode')==1 and not read('link_role'),(read('title_mode'),read('link_role'),read('joypad1_status_lo'))
            press(128);assert read('title_mode')==2 and not read('link_role')
            press(32);assert read('title_mode')==3 and not read('link_role')
            press(32);assert read('title_mode')==0
            press(8);assert read('screen')==1
            press(256);assert read('screen')==2
            press(256);press(8);assert read('screen')==1
            press(256);assert read('screen')==4
            report['before_opt_in']=api.command(f"READ_PROFILE {sym['_ReadKey']//2} 1")
            assert report['before_opt_in']['samples'][0]['hits']==0,report
            press(1024|4)
            api.command(f"WRITE_MEM SRAM {sym['link_ready']} 1")
            press(1024|2048|8);assert read('chat_keyboard')==1
            report['after_opt_in']=api.command(f"READ_PROFILE {sym['_ReadKey']//2} 1")
            assert report['after_opt_in']['samples'][0]['hits']>0,report
            report['title_start_modes']=[]
            for role in (1,2,3):
                api.command('LOAD_ROM WAIT '+(out/'LINKAWAK.UZE').as_posix());api.frames(180);ready()
                press(32)
                if role==2:press(128)
                if role==3:press(32)
                assert read('title_mode')==role and not read('link_role')
                press(8);press(32) # Deliberately choose a different save slot.
                press(256);press(256);press(8);press(256)
                assert read('screen')==4 and read('link_role')==role and read('link_slot')==1
                report['title_start_modes'].append(role)
            report['passed']=True;print(json.dumps(report,indent=2))
        finally:
            (out/'results.json').write_text(json.dumps(report,indent=2))
            if api:api.close()
            if proc.poll() is None:proc.terminate()
            proc.wait(timeout=10)

if __name__=='__main__':main()
