#!/usr/bin/env python3
"""Exercise title options with joypads and read-only AVR observations."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import socket
import subprocess
import time
from test_uzenet_live_match import Api,ROOT
from capture_spi_frame import capture_spi
from PIL import Image


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',type=Path,required=True);p.add_argument('--work-dir',type=Path,required=True)
    args=p.parse_args();work=args.work_dir.resolve();work.mkdir(exist_ok=True,parents=True)
    for name in ('3dBilliards.uze','3dBilliards.elf'):shutil.copy2(ROOT/'default'/name,work/name)
    symbols={}
    for line in subprocess.check_output(['avr-nm','-S',str(work/'3dBilliards.elf')],text=True).splitlines():
        f=line.split()
        if len(f)==4 and f[0].startswith('0080'):symbols[f[3].split('.lto_priv')[0]]=(int(f[0],16)-0x800000,int(f[1],16))
        elif len(f)==3 and f[2]=='__bss_end':symbols[f[2]]=(int(f[0],16)-0x800000,0)
    cfg=work/'config.cfg';cfg.write_text('ResidentBootloader="0"\nSerialEnabled="0"\nFrameRateLimiter="0"\nFrameMerge="0"\nRenderPath="3"\n')
    with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
    log=(work/'emulator.log').open('w');api=None
    proc=subprocess.Popen([str(args.emulator.resolve()),'--headless','--paused','--unthrottled',
        '--config',str(cfg),'--api-port',str(port),str(work/'3dBilliards.uze')],cwd=work,
        env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'),stdout=log,stderr=log)
    checks={}
    try:
        for _ in range(100):
            try:api=Api(port);break
            except OSError:time.sleep(.1)
        assert api;api.sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
        def value(name):
            address,size=symbols[name];return int.from_bytes(api.memory('SRAM',address,size),'little')
        def capture(path):
            run(8);capture_spi(api,symbols['bitmap_front'][0],path,ROOT/'docs/validation/flat3d_palette.json')
        def run(n):
            api.frames(n);assert not api.command('WATCH HIT')['hit']
        def press(mask,target=None):
            api.command(f'SET_INPUT 0 {mask} 10000');run(4)
            if target is not None:
                for _ in range(60):
                    if value('gState')==target:break
                    run(2)
                else:raise AssertionError((mask,target,value('gState')))
            api.command('SET_INPUT 0 0 0');run(8)
        run(240)
        for _ in range(100):
            if value('gBitmapFrames')>=2:break
            run(30)
        else:raise AssertionError('Orbit cache boot did not complete')
        assert value('gState')==0 and value('gPlaceX')==0
        end=symbols['__bss_end'][0];api.command(f'WATCH SET 0 SRAM W {end} {end+63}')
        api.command('WATCH SET 1 SRAM W 3952 3967')
        # Compare a cold local start with one entered after the complete demo.
        def raw(name):
            address,size=symbols[name];return api.memory('SRAM',address,size)
        press(8,3);fresh=(raw('gM'),raw('gBall'))
        press(8,2);press(4,0)
        capture(work/'title-local.png')
        api.screenshot(work/'title-scanout.png')
        before=raw('gBall');seen=0;frames=[];shots=set()
        for frame in range(160):
            run(6);front=value('bitmap_front')
            pose=api.memory('SPIRAM',front*16384+13616+80,1)[0]
            assert pose&64;seen|=1<<(pose&63)
            index=raw('gM')[14]
            if index:shots.add(index)
            image=work/f'title-idle-{frame:02d}.png'
            capture_spi(api,symbols['bitmap_front'][0],image,ROOT/'docs/validation/flat3d_palette.json')
            frames.append(Image.open(image).convert('RGB'))
        assert seen==(1<<64)-1,(seen,value('camera_pose'))
        assert before!=raw('gBall') and value('gState')==0 and value('gPlaceX')==0
        frames[0].save(work/'title-idle.gif',save_all=True,append_images=frames[1:],duration=100,loop=0)
        checks.update(idle_sweep_all_64_orbit_views=True,title_demo_balls_move=True)
        eight=False;looped=False;first_ticks=value('gPhysicsTicks');first_video=api.command('GET_FRAME')['frame']
        for _ in range(600):
            run(12);m=raw('gM');balls=raw('gBall');index=m[14]
            assert value('gState')==0 and value('gPlaceX')==0
            if index:shots.add(index)
            eight|=bool(balls[5*54+41])
            if eight and index==0:looped=True;break
        assert shots==set(range(1,7)) and eight and looped,(shots,eight,looped)
        fields=api.command('GET_FRAME')['frame']-first_video;ticks=(value('gPhysicsTicks')-first_ticks)&65535
        rate=ticks*60/fields;assert 21<=rate<=23,rate
        checks.update(full_six_shot_rack_and_loop=True,eight_pocketed=True,demo_physics_hz=round(rate,3))
        press(16);assert value('gPlaceX')==4
        capture(work/'title-instructions.png')
        press(2,1);assert value('gPlaceX')==0;capture(work/'instructions-rules.png')
        api.command(f'EMU_SET video_dump_file {work/"instructions.MP4"}');api.command('EMU_SET video_dump_autoinc 0')
        api.command('EMU_SET video_dump_omit_messages 1');api.command('EMU_SET video_dump_active 1')
        for page in range(1,6):
            press(128);assert value('gPlaceX')==page
            capture(work/f'instructions-{page}.png')
        press(2);assert value('gPlaceX')==0
        press(64);assert value('gPlaceX')==5
        api.command('EMU_SET video_dump_active 0')
        press(1,0);assert value('gPlaceX')==4
        press(32);assert value('gPlaceX')==0
        checks.update(cursor_wrap=True,instructions_pages_and_return=True)
        press(32);assert value('gPlaceX')==1 and value('gNetSelected')==1
        capture(work/'title-online.png')
        press(2,14);capture(work/'online-entry.png')
        press(1,0);assert value('gPlaceX')==1
        checks['online_entry_and_cancel']=True
        press(32);assert value('gPlaceX')==2
        capture(work/'title-practice.png')
        press(2,15);assert value('gPractice')&1
        capture(work/'practice-entry.png')
        press(8,2);press(4,0);assert value('gPlaceX')==2
        checks['practice_entry_and_return']=True
        press(32);assert value('gPlaceX')==3
        press(64);assert value('gRaceIndex')==0
        press(64);assert value('gRaceIndex')==2
        capture(work/'title-race-five.png')
        press(128);assert value('gRaceIndex')==0
        press(2);assert value('gRaceIndex')==1 and value('gState')==0
        checks['race_one_three_five_wrap']=True
        for _ in range(3):press(16)
        assert value('gPlaceX')==0
        press(8,3);assert value('gRaceIndex')==1
        assert fresh==(raw('gM'),raw('gBall')),'Demo leaked into the new match'
        checks['clean_local_start_after_demo']=True
        capture(work/'local-entry.png')
        press(8,2);press(4,0);assert value('gPlaceX')==0 and value('gRaceIndex')==1
        checks.update(local_entry_and_return=True,race_setting_retained=True)
        report=dict(passed=True,rom_sha256=hashlib.sha256((work/'3dBilliards.uze').read_bytes()).hexdigest(),
            controller_only=True,state_writes=0,checks=checks,watch_hits=0,static_guard_bytes=64,
            main_stack_margin_watch_bytes=16,online_session_connected=False,hardware_tested=False)
        (work/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
    finally:
        if api:api.close()
        if proc.poll() is None:proc.terminate()
        proc.wait(timeout=10);log.close()


if __name__=='__main__':main()
