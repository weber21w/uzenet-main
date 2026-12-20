"""Inspect title, local versus and connection-error recovery in the current emulator."""
import json
import os
from pathlib import Path
import socket
import subprocess
import sys
import time

R = Path(__file__).resolve().parents[1]
U = Path(os.environ.get('UZEBOX_ROOT', str(R.parents[2]/'uzebox-master')))
sys.path.insert(0,str(U/'demos/SFA2/tools'))
from emulator_api import Api
name = sys.argv[1] if len(sys.argv)>1 else 'MegatrisNet'
stack_only = '--stack-only' in sys.argv
symbols = {v[-1]:int(v[0],16) for line in subprocess.check_output(['avr-nm',str(R/'default'/f'{name}.elf')],text=True).splitlines() if len(v:=line.split())==3}
symbols.update({k.split('.lto_priv.')[0]:v for k,v in list(symbols.items()) if '.lto_priv.' in k})
D = R/'default/visual-test'/(name+('-stack' if stack_only else ''))
D.mkdir(parents=True,exist_ok=True)
with socket.socket() as sock:
    sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\nResidentBootloader=0\n')
emulator = os.environ.get('UZEBOX_EMULATOR',str(R.parents[2]/'cuzebox-dev-green-led/cuzebox-ex-main/cuzebox'))
with (D/'emulator.log').open('w') as log:
    proc = subprocess.Popen(([emulator,str(R/'default'/f'{name}.uze')] if stack_only else [emulator,'--headless','--paused','--config',str(D/'config.cfg'),'--api-port',str(port),str(R/'default'/f'{name}.uze')]),cwd=D,
        env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy','SDL_RENDER_DRIVER':'software'},stdout=log,stderr=log)
    try:
        for _ in range(100):
            try: a=Api(port);a.sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);break
            except OSError: assert proc.poll() is None;time.sleep(.1)
        else: raise RuntimeError('Emulator startup failed')
        a.frames(60)
        def press(mask):
            a.command(f'SET_INPUT 0 {mask} 4');a.frames(4)
            a.command('SET_INPUT 0 0 4');a.frames(4)
        def picture(file):
            if stack_only: return
            # Complete a presented frame before reading the current renderer.
            a.command('RESUME');time.sleep(.3);a.command('PAUSE');a.screenshot(D/file)
        picture('title.bmp')
        press(32);press(8);a.frames(200)
        assert a.memory('SRAM',symbols['vsMode'],1)==bytes([1])
        picture('game.bmp')
        press(8)  # pause
        picture('pause.bmp')
        # Return through the game's own pause menu; no emulator reload needed.
        press(16);press(8);a.frames(30)
        if name=='MegatrisNet':
            press(32);press(8);a.frames(200)
            picture('connection-error.bmp')
            press(8);a.frames(60)
            assert a.memory('SRAM',symbols['networkMode'],1)==bytes([0])
        if name in ('MegatrisOffline','MegatrisNet'):
            # Online returns with option 2 selected; offline versus with option 1.
            for _ in range(2 if name=='MegatrisNet' else 1): press(32)
            for _ in range(5): press(128)
            assert a.memory('SRAM',symbols['cpuSkill'],1)==bytes([9])
            stack_supported=True
            try: a.command('STACK_PROBE CLEAR')
            except RuntimeError as e:
                if 'Unknown command' not in str(e): raise
                stack_supported=False
            press(8);a.frames(120)
            assert a.memory('SRAM',symbols['cpuMode'],1)==bytes([1])
            states=[]
            for _ in range(10):
                a.frames(120)
                states.append(a.memory('SRAM',symbols['fields']+345,345).hex())
            assert len(set(states)) > 5, 'CPU field did not advance'
            assert any(a.memory('SRAM',symbols['cpuAi'],42)), 'CPU planner inactive'
            picture('cpu-skill9.bmp')
            gap=None
            if stack_supported:
                stack=a.command('STACK_PROBE')
                gap=stack['minimum_sp']+1-(symbols['__bss_end']&65535)
                assert gap>0, stack
            print('CPU stack clearance:',gap,flush=True)
            if name=='MegatrisNet':
                # Return from CPU to online entry, overwrite the union, then
                # return to CPU without rebooting; repeat to catch stale state.
                for _ in range(2):
                    press(8);press(16);press(8);a.frames(30)
                    press(16);press(16);press(8);a.frames(200)
                    assert a.memory('SRAM',symbols['cpuMode'],1)==bytes([0])
                    press(8);a.frames(30)
                    press(32);press(32);press(8);a.frames(360)
                    assert a.memory('SRAM',symbols['cpuMode'],1)==bytes([1])
                    assert a.memory('SRAM',symbols['cpuSkill'],1)==bytes([9])
                if stack_supported:
                    stack=a.command('STACK_PROBE')
                    gap=stack['minimum_sp']+1-(symbols['__bss_end']&65535)
                    assert gap>0,stack
            (D/'cpu-results.json').write_text(json.dumps(dict(skill=9,frames=1200,
                distinct_field_states=len(set(states)),stack_gap=gap,mode_switches=4 if name=='MegatrisNet' else 0,passed=True),indent=2)+'\n')
        from PIL import Image
        if stack_only: assert stack_supported, 'This emulator does not support STACK_PROBE'
        for file in (() if stack_only else ('title.bmp','game.bmp')):
            im=Image.open(D/file).convert('RGB')
            assert len(im.getcolors(im.width*im.height))>8, 'Blank or monochrome image'
            im.save(D/file.replace('.bmp','.png'))
        (D/'results.json').write_text(json.dumps(dict(passed=True,visual_checks=not stack_only,rom=name,local_versus=True,error_recovery=name=='MegatrisNet'),indent=2)+'\n')
        a.close()
        print(name+': local gameplay, CPU skill 9, mode transitions and applicable connection-error recovery OK'+(' (stack checks)' if stack_only else ' (visual checks)'))
    finally:
        proc.terminate();proc.wait(timeout=10)

