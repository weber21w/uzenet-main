#!/usr/bin/env python3
"""Exercise both physical mouse ports through emulator serial controller packets."""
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


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',type=Path,required=True);p.add_argument('--work-dir',type=Path,required=True)
    args=p.parse_args();work=args.work_dir.resolve();work.mkdir(exist_ok=True,parents=True)
    for name in ('3dBilliards.uze','3dBilliards.elf'):shutil.copy2(ROOT/'default'/name,work/name)
    symbols={}
    for line in subprocess.check_output(['avr-nm','-S',str(work/'3dBilliards.elf')],text=True).splitlines():
        f=line.split()
        if len(f)==4 and f[0].startswith('0080'):symbols[f[3].split('.lto_priv')[0]]=(int(f[0],16)-0x800000,int(f[1],16))
        elif len(f)==3 and f[0].startswith('0080') and f[2] in ('joypad1_status_hi','joypad2_status_hi'):symbols[f[2]]=(int(f[0],16)-0x800000,2)
        elif len(f)==3 and f[2]=='__bss_end':symbols[f[2]]=(int(f[0],16)-0x800000,0)
    cfg=work/'config.cfg'
    base='ResidentBootloader="0"\nSerialEnabled="0"\nFrameRateLimiter="0"\nFrameMerge="0"\nRenderPath="3"\n'
    packets=[[0x8000,0],[0x8000,0]]
    types=[2,2]
    def configuration():
        text=base+'TapSlotVdev0_0=0\nTapSlotVdev1_0=1\n'
        for p,(lo,hi) in enumerate(packets):
            text+=f'VDevUsed{p}=1\nVDevType{p}={types[p]}\nVDevLow16{p}={lo}\nVDevHigh16{p}={hi}\n'
            for b in range(4):text+=f'VDevBindType{p}_{b}=0\n'
        cfg.write_text(text)
    configuration()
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
        def run(n):
            api.frames(n);assert not api.command('WATCH HIT')['hit']
        def signed(name):
            address,size=symbols[name];return int.from_bytes(api.memory('SRAM',address,size),'little',signed=True)
        def match():
            address,size=symbols['gM'];return api.memory('SRAM',address,size)
        def packet(port,buttons=0,dx=0,dy=0,pad=0):
            def sm(n):return abs(n)|(128 if n<0 else 0)
            motion=(sm(dy)<<8)|sm(dx)
            types[port]=2
            packets[port]=[0x8000|buttons|pad,int(f'{motion:016b}'[::-1],2)]
            configuration();api.command('CONFIG RELOAD')
        def release():
            for p in range(2):packet(p)
            run(10)
        def click(port,buttons=0x200):
            packet(port,buttons);run(6);release()
        def motion(port,dx=0,dy=0,pad=0):
            # Menus can now spend several fields advancing the attract rack.
            # Keep one relative packet available until GPIO has sampled it.
            aiming=state() in (4,5,6)
            def sampled_state():return (match()[7:14] if aiming else b'',value('gFineQuarter') if aiming else 0,signed('gPlaceX'),signed('gPlaceY'))
            before=sampled_state()
            packet(port,dx=dx,dy=dy,pad=pad)
            for _ in range(12):
                run(1)
                after=sampled_state()
                if value(f'joypad{port+1}_status_hi') or after!=before:break
            packet(port);run(10)
        def state():return value('gState')
        run(240)
        for _ in range(100):
            if value('gBitmapFrames')>=2:break
            run(30)
        else:raise AssertionError('Orbit cache boot did not complete')
        assert state()==0 and value('gPlaceX')==0
        end=symbols['__bss_end'][0];api.command(f'WATCH SET 0 SRAM W {end} {end+63}')
        api.command('WATCH SET 1 SRAM W 3952 3967')
        # Either mouse can navigate Instructions and return to the title.
        motion(1,dy=64);assert value('gPlaceX')==4
        click(1);assert state()==1 and value('gPlaceX')==0
        click(0);assert state()==1 and value('gPlaceX')==1
        motion(1,dy=32);assert value('gPlaceX')==3
        api.screenshot(work/'mouse-instructions.png')
        click(1,0x100);assert state()==0 and value('gPlaceX')==4
        checks['instructions_mouse_pages_and_return']=True
        # P2 alone starts practice, and either port can edit it.
        motion(1,dy=-32);assert value('gPlaceX')==2,(value('gPlaceX'),value('gPlaceY'))
        click(1);assert state()==15
        old=signed('gPlaceX');motion(1,dx=4);assert signed('gPlaceX')==old+4
        old=signed('gPlaceY');motion(0,dy=3);assert signed('gPlaceY')==old+3
        click(0,0x100);assert state()==17
        click(1);assert value('gPracticeBall')==1 and state()==15
        click(1,0x100);motion(0,dy=16);click(0)
        address,size=symbols['gBall'];balls=api.memory('SRAM',address,size)
        assert state()==15 and balls[54+41]
        click(0,0x100);motion(1,dy=32)
        api.screenshot(work/'mouse-practice-options.png');click(1)
        balls=api.memory('SRAM',address,size)
        assert all(balls[i*54+41] for i in range(1,16))
        checks['mouse_only_practice_next_hide_clear']=True
        click(1,0x300);assert state()==4
        angle=int.from_bytes(match()[7:9],'little')*4+value('gFineQuarter');power=match()[9]
        motion(1,dx=3,dy=-5)
        assert int.from_bytes(match()[7:9],'little')*4+value('gFineQuarter')==(angle+3)%1440
        assert match()[9]==power+5
        # A SuperMouse packet carries NES pad bits and motion in the same field.
        before=match()[9];motion(0,dx=1,pad=16);assert match()[9]>before
        checks['single_player_either_port_and_supermouse']=True
        # Right-button dragging moves only the camera. A click still opens spin.
        setup=match();fine=value('gFineQuarter')
        ball_address,ball_size=symbols['gBall'];before_balls=api.memory('SRAM',ball_address,ball_size)
        packet(1,buttons=0x100,dx=16);run(2)
        packet(1,buttons=0x100);run(40);release()
        assert state()==4 and value('camera_goal')&64
        assert match()==setup and value('gFineQuarter')==fine
        assert api.memory('SRAM',ball_address,ball_size)==before_balls
        api.screenshot(work/'mouse-manual-view.png')
        packet(1,buttons=0x100,dy=-16);run(2);packet(1,buttons=0x100);run(50);release()
        assert value('camera_pose')==0 and value('camera_goal')&64 and match()==setup
        packet(1,buttons=0x100,dy=16);run(2);packet(1,buttons=0x100);run(40);release()
        assert not(value('camera_goal')&64) and state()==4 and match()==setup
        checks['mouse_only_center_and_restore_auto']=True
        checks['right_drag_camera_without_changing_shot']=True
        angle=int.from_bytes(match()[7:9],'little')*4+value('gFineQuarter');power=match()[9]
        types[0]=1;packets[0]=[16,0]
        packet(1,dx=2);run(1);packet(1)
        packets[0]=[0,0];configuration();api.command('CONFIG RELOAD');run(10);packet(0)
        assert int.from_bytes(match()[7:9],'little')*4+value('gFineQuarter')==(angle+2)%1440
        assert match()[9]>power
        checks['separate_joypad_and_mouse_simultaneous']=True
        api.screenshot(work/'mouse-practice-aim.png')
        click(1,0x100);assert state()==5
        motion(0,dx=4,dy=-3);assert int.from_bytes(match()[10:11],'little',signed=True)==4
        click(1,0x100);assert state()==6
        motion(1,dy=-7);assert match()[12]==7
        click(0,0x100);assert state()==4
        click(1,0x300);assert state()==2
        click(0,0x100);assert state()==0
        # Move to local match with P2, then only the active seat may act.
        motion(1,dy=-127);assert value('gPlaceX')==0
        click(1);assert state()==3
        before=(signed('gPlaceX'),signed('gPlaceY'))
        motion(1,dx=7,dy=3);click(1)
        assert state()==3 and before==(signed('gPlaceX'),signed('gPlaceY'))
        motion(0,dx=3);assert signed('gPlaceX')==before[0]+3
        click(0);assert state()==4
        # Miss deliberately at minimum power; the foul gives P2 ball in hand.
        motion(0,dy=127);motion(0,dy=127);assert match()[9]==2
        click(0);assert state() in (9,10,11,3)
        for _ in range(400):
            if state() in (3,12) and match()[0]==1:break
            run(30)
        else:raise AssertionError(('P2 turn',state(),match()[0]))
        if state()==12:click(1,0x100)
        assert state()==3 and match()[0]==1
        before=(signed('gPlaceX'),signed('gPlaceY'))
        motion(0,dx=7,dy=3);click(0)
        assert state()==3 and before==(signed('gPlaceX'),signed('gPlaceY'))
        motion(1,dx=3);assert signed('gPlaceX')==before[0]+3
        click(1);assert state()==4
        checks['two_local_mice_port_ownership_both_turns']=True
        api.screenshot(work/'mouse-player-two.png')
        # Neither sensitivity bits nor holding a click should select spin/fire twice.
        packet(1,buttons=0xc00);run(10);release();assert state()==4
        click(1,0x300);assert state()==2
        packet(1,buttons=0x200);run(30);assert state()==4
        run(30);assert state()==4
        release();checks['sensitivity_filter_and_click_edges']=True
        checks['mouse_spin_elevation_pause_and_title']=True
        report=dict(passed=True,rom_sha256=hashlib.sha256((work/'3dBilliards.uze').read_bytes()).hexdigest(),
            controller_only=True,physical_serial_packets=True,state_writes=0,checks=checks,watch_hits=0,static_guard_bytes=64,
            main_stack_margin_watch_bytes=16,online_session_connected=False,hardware_tested=False)
        (work/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
    finally:
        if api:api.close()
        if proc.poll() is None:proc.terminate()
        proc.wait(timeout=10);log.close()


if __name__=='__main__':main()
