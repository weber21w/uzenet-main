#!/usr/bin/env python3
"""Controller-only AVR practice/retry, fine aiming and full local match test."""
import argparse
import ctypes as C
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
    p.add_argument('--emulator',type=Path,required=True)
    p.add_argument('--planner',type=Path,required=True)
    p.add_argument('--work-dir',type=Path,required=True)
    p.add_argument('--attach',action='store_true')
    args=p.parse_args();work=args.work_dir.resolve();work.mkdir(parents=True,exist_ok=True)
    if not args.attach:
        for name,source in [('TESTED.UZE','Uze8Ball.uze'),('TESTED.elf','Uze8Ball.elf')]:shutil.copy2(ROOT/'default'/source,work/name)
    symbols={}
    for line in subprocess.check_output(['avr-nm','-S',str(work/'TESTED.elf')],text=True).splitlines():
        f=line.split()
        if len(f)==4 and f[0].startswith('0080'):symbols[f[3].split('.lto_priv')[0]]=(int(f[0],16)-0x800000,int(f[1],16))
        elif len(f)==3 and f[2]=='__bss_end':symbols[f[2]]=(int(f[0],16)-0x800000,0)
    library=C.CDLL(str(args.planner.resolve()));library.DriverLoad.argtypes=[C.c_void_p,C.c_void_p]
    library.DriverPlan.argtypes=[C.c_int,C.POINTER(C.c_int32)]
    library.DriverScore.argtypes=[C.c_int,C.c_int,C.c_int]
    cfg=work/'config.cfg';cfg.write_text('ResidentBootloader="0"\nSerialEnabled="0"\nFrameRateLimiter="0"\nFrameMerge="0"\nRenderPath="3"\n')
    with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    log=(work/'emulator.log').open('w');api=None;recording=False;started=time.monotonic();last_update=started
    if args.attach:
        endpoint=json.loads((work/'endpoint.json').read_text());port=endpoint['port'];proc=None
    else:
        proc=subprocess.Popen([str(args.emulator.resolve()),'--headless','--paused','--unthrottled',
            '--config',str(cfg),'--api-port',str(port),str(work/'TESTED.UZE')],cwd=work,
            env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'),stdout=log,stderr=log)
    report=dict(rom_sha256=hashlib.sha256((work/'TESTED.UZE').read_bytes()).hexdigest(),controller_only=True,
        state_writes=0,online=False,hardware_tested=False,shots=[],checks={},passed=False)
    if args.attach:report=json.loads((work/'result.json').read_text())
    def save():
        report['elapsed_seconds']=round(time.monotonic()-started,2)
        (work/'result.json').write_text(json.dumps(report,indent=2)+'\n')
    try:
        for _ in range(100):
            try:api=Api(port);break
            except OSError:time.sleep(.1)
        assert api;api.sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
        def read(name):
            address,size=symbols[name];return api.memory('SRAM',address,size)
        def value(name):return int.from_bytes(read(name),'little')
        def state():return value('gState')
        def data(name):
            match=read('gM')
            return {'angle':int.from_bytes(match[7:9],'little'),'power':match[9],
                    'x':int.from_bytes(read('gPlaceX'),'little',signed=True),
                    'y':int.from_bytes(read('gPlaceY'),'little',signed=True)}[name]
        def run(fields):
            nonlocal last_update
            api.frames(fields)
            assert not api.command('WATCH HIT')['hit']
            if time.monotonic()-last_update>25:
                last_update=time.monotonic();save()
                print(json.dumps(dict(elapsed=round(last_update-started),state=state(),shots=len(report['shots']),checks=report['checks'])),flush=True)
            assert time.monotonic()-started<1800,'Integration test deadline'
        def owner():
            return read('gM')[0] if not (value('gPractice')&1) and state() not in (0,1,14,13) else 0
        def pad(mask,fields=4):
            api.command(f'SET_INPUT {owner()} {mask} 100000');run(fields)
        def neutral():
            api.command('SET_INPUT 0 0 0');api.command('SET_INPUT 1 0 0');run(8)
        def press(mask,targets=None):
            pad(mask,2)
            if targets is not None:
                for _ in range(200):
                    if state() in targets:break
                    run(2)
                else:raise AssertionError(('input/state',mask,targets,state()))
            else:run(2)
            neutral()
        def move(name,target,negative,positive,cyclic=False):
            for attempt in range(2000):
                now=data(name);delta=target-now
                if cyclic:delta=(delta+180)%360-180
                tolerance=0 if name=='angle' else 2
                if abs(delta)<=tolerance:
                    neutral()
                    if abs(data(name)-target)<=tolerance:return
                    continue
                direction=positive if delta>0 else negative
                if abs(delta)<=4:
                    neutral();api.command(f'SET_INPUT {owner()} {direction} {1+attempt%3}');run(6);neutral()
                else:pad(direction|(1 if name=='angle' else 0),max(1,min(12,(abs(delta)-4)//2)))
            raise AssertionError(('could not set',name,target,data(name)))
        if not args.attach:
            run(240);assert state()==0
            end=symbols['__bss_end'][0];api.command(f'WATCH SET 0 SRAM W {end} {end+63}')
            api.command('WATCH SET 1 SRAM W 3952 3967')
            api.screenshot(work/'title.png')
            press(128);press(128);assert value('gNetSelected')==2
            press(8,[15]);assert value('gPractice')&1
            press(4);assert all(read('gBall')[i*54+41] for i in range(1,16))
            press(2048);assert value('gPracticeBall')==1
            pad(64,32);neutral();object_x=data('x');assert 64<=object_x<=120;press(2)
            assert int.from_bytes(read('gBall')[54:58],'little',signed=True)==object_x*65536
            api.screenshot(work/'practice-editor.png')
            press(512,[4]);pad(256|128,4);neutral()
            assert value('gFineQuarter')==1 and data('angle')==0
            api.screenshot(work/'fine-aim.png')
            balls,match,fraction=read('gBall'),read('gM'),read('gFineQuarter')
            video=work/'practice-shot.MP4'
            api.command(f'EMU_SET video_dump_file {video}');api.command('EMU_SET video_dump_autoinc 0')
            api.command('EMU_SET video_dump_omit_messages 1');api.command('EMU_SET video_dump_active 1');recording=True
            press(2,[9,10])
            for _ in range(500):
                if state()==16:break
                run(24)
            else:raise AssertionError(('practice did not settle',state()))
            api.screenshot(work/'practice-result.png')
            assert read('gRackWins')==bytes(2)
            press(2,[4]);assert read('gBall')==balls and read('gM')==match and read('gFineQuarter')==fraction
            report['checks'].update(practice_editor=True,quarter_degree_aim=True,practice_shot_settled=True,
                                    exact_spi_retry=True,practice_does_not_score=True)
            press(8,[2]);press(2,[4]);assert read('gBall')==balls
            report['checks']['paused_retry']=True
            api.command('EMU_SET video_dump_active 0');recording=False
            press(8,[2]);press(4,[0]);assert not (value('gPractice')&1)
            # Select LOCAL and race-to-one entirely through the title controller.
            press(128);assert value('gNetSelected')==0
            for _ in range(3):press(32)
            press(64);assert value('gRaceIndex')==0
            for _ in range(3):press(16)
            press(8,[3]);planned=None
        else:
            neutral()
        for _ in range(500):
            current=state()
            if current in (9,10,11):run(24);continue
            if current==13:
                assert value('gMatchFlags')&1
                report['score']=list(read('gRackWins'));report['final_foul']=value('gLastFoul')
                assert report['final_foul']==0,'Match must finish on a legal called eight'
                api.screenshot(work/'match-result.png');break
            if current==12:press(2);continue
            if current==3:
                library.DriverLoad(read('gBall'),read('gM'));out=(C.c_int32*8)();library.DriverPlan(1,out);planned=list(out)
                move('x',planned[0],64,128);move('y',planned[1],16,32);press(2,[4,7]);continue
            assert current in (4,7),current
            library.DriverLoad(read('gBall'),read('gM'));out=(C.c_int32*8)();library.DriverPlan(0,out);planned=list(out)
            if current==7:
                desired=planned[4] if planned[4]!=255 else read('gM')[13]
                for _ in range(6):
                    if read('gM')[13]==desired:break
                    press(128)
                assert read('gM')[13]==desired;press(2,[4])
            move('angle',planned[2],64,128,True);move('power',planned[3],32,16)
            # Local controller sampling can settle two power units either
            # side of the target. Evaluate that actual setting before firing,
            # and refine the angle through the same ordinary joypad controls.
            library.DriverLoad(read('gBall'),read('gM'))
            selected=data('angle');power=data('power');pocket=read('gM')[13]
            best=library.DriverScore(selected,power,pocket);best_angle=selected
            for delta in (-2,-1,1,2):
                angle=(selected+delta)%360;score=library.DriverScore(angle,power,pocket)
                if score>best:best=score;best_angle=angle
            if best < -5000:
                for angle in range(360):
                    score=library.DriverScore(angle,power,pocket)
                    if score>best:best=score;best_angle=angle
            move('angle',best_angle,64,128,True)
            report['shots'].append(dict(number=len(report['shots'])+1,player=read('gM')[0],plan=planned,actual_power=data('power')))
            report['shots'][-1].update(actual_angle=data('angle'),actual_setting_score=best)
            press(2,[9,10]);save()
        else:raise AssertionError('Local match did not finish')
        report['checks']['full_local_match']=True
        press(2,[3]);assert read('gRackWins')==bytes(2) and not value('gMatchFlags') and value('gRaceIndex')==0
        report['checks']['one_button_rematch']=True
        api.screenshot(work/'rematch.png')
        report.update(passed=True,watch_hits=0,static_guard_bytes=64,main_stack_margin_watch_bytes=16)
        save();print(json.dumps({k:v for k,v in report.items() if k!='shots'}),flush=True)
    except Exception as exc:
        report['failure']=repr(exc);save()
        if api:api.screenshot(work/'failure.png')
        raise
    finally:
        if api:
            if recording:api.command('EMU_SET video_dump_active 0')
            api.close()
        if proc is not None:
            if proc.poll() is None:proc.terminate()
            proc.wait(timeout=10)
        else:
            try:os.kill(endpoint['emulator_pid'],15)
            except ProcessLookupError:pass
        log.close()


if __name__=='__main__':main()
