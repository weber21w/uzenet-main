#!/usr/bin/env python3
"""Compare controller-driven AVR break timing; optionally record video frames."""
import argparse
import json
import os
from pathlib import Path
import socket
import shutil
import subprocess
import sys
import time

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT.parents[1]/'demos/SFA2/tools'))
from emulator_api import Api

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',type=Path,required=True)
    p.add_argument('--rom',type=Path,required=True)
    p.add_argument('--elf',type=Path,required=True)
    p.add_argument('--work-dir',type=Path,required=True)
    p.add_argument('--capture',action='store_true')
    p.add_argument('--power',type=int,default=70)
    p.add_argument('--capture-fields',type=int,default=360)
    p.add_argument('--capture-step',type=int,choices=(1,2),default=2,
                   help='Capture every video field (1) to expose alternating-field flicker')
    p.add_argument('--stack-guard',action='store_true')
    p.add_argument('--dump-profile',action='store_true')
    p.add_argument('--sample-fields',type=int,default=16)
    args=p.parse_args();work=args.work_dir.resolve();work.mkdir(parents=True,exist_ok=True)
    # Freeze the tested bytes and symbols before another build can replace
    # default/. Timing receipts must identify the cartridge actually loaded.
    tested_rom=work/'TESTED.UZE';tested_elf=work/'tested.elf'
    shutil.copy2(args.rom,tested_rom);shutil.copy2(args.elf,tested_elf)
    symbols={}
    for line in subprocess.check_output(['avr-nm','-S',str(tested_elf)],text=True).splitlines():
        f=line.split()
        if len(f)==4:symbols[f[3].split('.lto_priv')[0]]=(int(f[0],16),int(f[1],16))
        elif len(f)==3:symbols[f[2]]=(int(f[0],16),0)
    cfg=work/'config.cfg';cfg.write_text('ResidentBootloader="0"\nSerialEnabled="0"\nFrameRateLimiter="0"\nFrameMerge="0"\nRenderPath="3"\n')
    with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
    log=(work/'emulator.log').open('w');api=None
    proc=subprocess.Popen([str(args.emulator.resolve()),'--headless','--paused','--unthrottled','--config',str(cfg),'--api-port',str(port),str(tested_rom)],cwd=work,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'),stdout=log,stderr=log)
    try:
        for _ in range(100):
            try:api=Api(port);break
            except OSError:time.sleep(.1)
        assert api
        api.sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
        def field(name):
            addr,size=symbols[name];return api.memory('SRAM',addr-0x800000,size)
        def state():return int.from_bytes(field('gState'),'little')
        def pad(mask,fields=4):
            api.command(f'SET_INPUT 0 {mask} 100000');api.frames(fields)
            api.command('SET_INPUT 0 0 100000');api.frames(4)
        api.frames(180)
        if 'gBitmapFrames' in symbols:
            for _ in range(30):
                if int.from_bytes(field('gBitmapFrames'),'little')>=2:break
                api.frames(20)
            else:raise TimeoutError('Bitmap display did not initialize')
        def press_to(mask,target):
            api.command(f'SET_INPUT 0 {mask} 100000')
            for _ in range(100):
                api.frames(2)
                if state()==target:break
            else:raise AssertionError(f'Input {mask} did not reach state {target}; got {state()}')
            api.command('SET_INPUT 0 0 100000');api.frames(6)
        press_to(8,3);press_to(2,4)
        if 'bitmap_front' in symbols:
            from capture_spi_frame import capture_spi
            capture_spi(api,symbols['bitmap_front'][0]-0x800000,work/'opening-spi.png',ROOT/'docs/validation/flat3d_palette.json')
        assert 2<=args.power<=250 and not args.power%2
        for attempt in range(2000):
            power=field('gM')[9];delta=args.power-power
            if not delta:
                api.command('SET_INPUT 0 0 100000');api.frames(6)
                if field('gM')[9]==args.power:break
                continue
            mask=16 if delta>0 else 32
            if abs(delta)<=4:
                # A one-field pulse can fall between controller sampling and
                # game logic. Release fully between bounded corrective taps.
                api.command('SET_INPUT 0 0 100000');api.frames(4)
                api.command(f'SET_INPUT 0 {mask} 2');api.frames(5+attempt%3)
            else:
                api.command(f'SET_INPUT 0 {mask} 100000');api.frames(1)
        else:raise RuntimeError('Could not set shot power')
        api.command('SET_INPUT 0 0 100000');api.frames(6)
        assert field('gM')[9]==args.power
        if args.stack_guard:
            end=symbols['__bss_end'][0]-0x800000
            api.command(f'WATCH SET 0 SRAM W {end} {end+63}')
        api.command('PROFILE CLEAR');api.command('PROFILE ON')
        physics=next(addr//2 for name,(addr,size) in symbols.items() if name.startswith('Billiards_StepWithPockets.'))
        api.command('SET_INPUT 0 2 4');api.frames(4);api.command('SET_INPUT 0 0 100000')
        frames=4;observations=[];capture=0
        for _ in range(1500):
            n=args.capture_step if args.capture and frames<args.capture_fields else args.sample_fields;api.frames(n);frames+=n
            hit=api.command('WATCH HIT');assert not hit['hit'],hit
            current=state();ticks=api.command(f'READ_PROFILE {physics} 1')['samples'][0]['hits']
            ball_addr,_=symbols['gBall'];b=api.memory('SRAM',ball_addr-0x800000,8);observations.append(dict(field=frames,state=current,physics_ticks=ticks,completed_ticks=int.from_bytes(field('gPhysicsTicks'),'little') if 'gPhysicsTicks'in symbols else None,cue_x=int.from_bytes(b[:4],'little',signed=True),cue_y=int.from_bytes(b[4:8],'little',signed=True)))
            if args.capture and frames<=args.capture_fields:
                api.screenshot(work/f'frame-{capture:05d}.png');capture+=1
            if current not in (9,10,11):break
        else:raise TimeoutError('Break did not settle')
        # Finish presentation after ResolveTurn; no game memory writes.
        api.frames(12);api.screenshot(work/'result.png')
        if 'bitmap_front' in symbols:
            capture_spi(api,symbols['bitmap_front'][0]-0x800000,work/'result-spi.png',ROOT/'docs/validation/flat3d_palette.json')
        if args.dump_profile:
            samples=[]
            for start in range(0,32768,256):
                for reply in api.commands([f'READ_PROFILE {p} 64' for p in range(start,start+256,64)]):
                    samples.extend(reply['samples'])
            (work/'profile.json').write_text(json.dumps(samples))
        result=dict(rom=str(tested_rom),program_sha256=__import__('hashlib').sha256(tested_rom.read_bytes()).hexdigest(),controller_only=True,state_writes=0,power=args.power,shot_fields=frames,physics_ticks=ticks,effective_physics_hz=round(ticks*60/frames,2),final_state=current,stack_guard_bytes=64 if args.stack_guard else None,capture_step_fields=args.capture_step if args.capture else None,final_ball_bytes=field('gBall').hex(),observations=observations)
        if 'gP'in symbols and 'gPhysicsTicks'in symbols:
            dt=int.from_bytes(field('gP')[:4],'little')/65536
            physics=[o for o in observations if o['state']==10]
            if physics and physics[0]['completed_ticks']==0:
                start=physics[0]['field'];end=next(o['field']for o in observations if o['completed_ticks']==ticks)
                result['physics_clock']=dict(start_field=start,end_field=end,elapsed_seconds=(end-start)/60,simulated_seconds=ticks*dt,time_scale=ticks*dt/((end-start)/60),maximum_lag_seconds=max((o['field']-start)/60-o['completed_ticks']*dt for o in physics))
            if 'gPhysicsFirstVideo'in symbols:
                first=int.from_bytes(field('gPhysicsFirstVideo'),'little');last=int.from_bytes(field('gPhysicsLastVideo'),'little');elapsed=(last-first)%65536
                result['completed_step_clock']=dict(elapsed_video_fields=elapsed,elapsed_seconds=elapsed/60,simulated_seconds=(ticks-1)*dt,time_scale=(ticks-1)*dt/(elapsed/60),maximum_lag_video_fields=int.from_bytes(field('gPhysicsWorstLag'),'little'))
        (work/'result.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps({k:v for k,v in result.items() if k!='observations'}))
    except Exception:
        if api:
            api.screenshot(work/'failure.png')
            print('failure state',state(), 'bitmap_ready',int.from_bytes(field('bitmap_ready'),'little') if 'bitmap_ready' in symbols else None,flush=True)
        raise
    finally:
        if api:api.close()
        if proc.poll() is None:proc.terminate()
        proc.wait(timeout=5);log.close()

if __name__=='__main__':main()
