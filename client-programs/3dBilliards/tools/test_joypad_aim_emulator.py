#!/usr/bin/env python3
"""Check actual AVR aiming with controller input and read-only observations."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import socket
import subprocess
import sys
import time

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT.parents[1]/'demos/SFA2/tools'))
from emulator_api import Api


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',type=Path,required=True)
    p.add_argument('--work-dir',type=Path,required=True)
    args=p.parse_args();work=args.work_dir.resolve();work.mkdir(parents=True,exist_ok=True)
    rom=ROOT/'default/Uze8Ball.uze';elf=ROOT/'default/Uze8Ball.elf'
    symbols={}
    for line in subprocess.check_output(['avr-nm','-S',str(elf)],text=True).splitlines():
        f=line.split()
        if len(f)==4 and f[0].startswith('0080'):
            symbols[f[3].split('.lto_priv')[0]]=(int(f[0],16)-0x800000,int(f[1],16))
        elif len(f)==3 and f[2]=='__bss_end':symbols[f[2]]=(int(f[0],16)-0x800000,0)
    cfg=work/'config.cfg';cfg.write_text('ResidentBootloader="0"\nSerialEnabled="0"\nFrameRateLimiter="0"\nFrameMerge="0"\nRenderPath="3"\n')
    with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
    log=(work/'emulator.log').open('w');api=None
    proc=subprocess.Popen([str(args.emulator.resolve()),'--headless','--paused','--unthrottled',
        '--config',str(cfg),'--api-port',str(port),str(rom)],cwd=work,
        env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'),stdout=log,stderr=log)
    try:
        for _ in range(100):
            try:api=Api(port);break
            except OSError:time.sleep(.1)
        assert api
        def field(name):
            address,size=symbols[name];return api.memory('SRAM',address,size)
        def state():return int.from_bytes(field('gState'),'little')
        def angle():return int.from_bytes(field('gM')[7:9],'little')
        def pad(mask,fields):
            api.command(f'SET_INPUT 0 {mask} 100000');api.frames(fields)
        def press_to(mask,target):
            pad(mask,2)
            for _ in range(100):
                if state()==target:break
                api.frames(2)
            else:raise AssertionError((mask,target,state()))
            pad(0,8)
        api.frames(240)
        assert state()==0
        end=symbols['__bss_end'][0]
        api.command(f'WATCH SET 0 SRAM W {end} {end+63}')
        api.command('WATCH SET 1 SRAM W 3952 3967')
        press_to(8,3);press_to(2,4)
        assert angle()==0
        samples=[]
        for expected in (1,2,3):
            pad(128,4);pad(0,8)
            assert angle()==expected,('right tap',expected,angle())
            samples.append(dict(action='right tap',angle=angle()))
        pad(64,4);pad(0,8);assert angle()==2
        initial=angle();pad(128,120);pad(0,8)
        slow=(angle()-initial)%360
        assert 2<=slow<=31,('slow sweep',slow)
        initial=angle();pad(1|128,120);pad(0,8)
        fast=(angle()-initial)%360
        assert fast>slow*2,('fast sweep',slow,fast)
        initial=angle();pad(128,4);pad(0,8)
        assert (angle()-initial)%360==1
        assert not api.command('WATCH HIT')['hit']
        api.screenshot(work/'aim.png')
        press_to(2,9)
        for _ in range(400):
            api.frames(12)
            assert not api.command('WATCH HIT')['hit']
            if state() not in (9,10,11):break
        else:raise TimeoutError('Controller-driven test shot did not settle')
        api.frames(12);api.screenshot(work/'break-result.png')
        receipt=dict(passed=True,rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),
            controller_only=True,state_writes=0,hardware_tested=False,online=False,
            independent_one_degree_taps=5,
            sweep_video_fields=120,slow_sweep_degrees=slow,fast_sweep_degrees=fast,
            stack_guard_bytes=64,main_stack_margin_watch_bytes=16,watch_hits=0,
            shot_settled=True,final_state=state(),samples=samples)
        (work/'result.json').write_text(json.dumps(receipt,indent=2)+'\n')
        print(json.dumps(receipt))
    finally:
        if api:api.close()
        if proc.poll() is None:proc.terminate()
        proc.wait(timeout=5);log.close()


if __name__=='__main__':main()
