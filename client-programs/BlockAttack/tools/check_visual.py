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
name = sys.argv[1] if len(sys.argv)>1 else 'BlockAttackNet'
symbols = {v[-1]:int(v[0],16) for line in subprocess.check_output(['avr-nm',str(R/'default'/f'{name}.elf')],text=True).splitlines() if len(v:=line.split())==3}
D = R/'default/visual-test'/name
D.mkdir(parents=True,exist_ok=True)
with socket.socket() as sock:
    sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\nResidentBootloader=0\n')
emulator = os.environ.get('UZEBOX_EMULATOR',str(R.parents[2]/'cuzebox-dev-green-led/cuzebox-ex-main/cuzebox'))
with (D/'emulator.log').open('w') as log:
    proc = subprocess.Popen([emulator,str(R/'default'/f'{name}.uze')],cwd=D,
        env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy','SDL_RENDER_DRIVER':'software'},stdout=log,stderr=log)
    try:
        for _ in range(100):
            try: a=Api(port);break
            except OSError: assert proc.poll() is None;time.sleep(.1)
        else: raise RuntimeError('Emulator startup failed')
        a.command('LOAD_ROM WAIT '+str(R/'default'/f'{name}.uze'))
        a.command(f'RUN_TO {symbols["BA_EnterTitle"]//2}');a.wait();a.frames(60)
        def press(mask):
            a.command(f'SET_INPUT 0 {mask} 4');a.frames(4)
            a.command('SET_INPUT 0 0 4');a.frames(4)
        def picture(file):
            # Complete a presented frame before reading the current renderer.
            a.command('RESUME');time.sleep(.3);a.command('PAUSE');a.screenshot(D/file)
        picture('title.bmp')
        if name=='BlockAttack': press(32)
        press(8);a.frames(200)
        assert a.memory('SRAM',symbols['ba_game_mode'],1)==bytes([1])
        assert a.memory('SRAM',symbols['ba_frontend_state'],1)==bytes([1])
        picture('game.bmp')
        press(8);press(1)  # offline pause, then B returns to title
        assert a.memory('SRAM',symbols['ba_frontend_state'],1)==bytes([0])
        if name=='BlockAttackNet':
            press(32);press(8);a.frames(200)
            assert a.memory('SRAM',symbols['ba_frontend_state'],1)==bytes([0])
            assert a.memory('SRAM',symbols['ba_title_status'],1)==bytes([3])
            picture('connection-error.bmp')
        from PIL import Image
        for file in ('title.bmp','game.bmp'):
            im=Image.open(D/file).convert('RGB')
            assert len(im.getcolors(im.width*im.height))>8, 'Blank or monochrome image'
            im.save(D/file.replace('.bmp','.png'))
        (D/'results.json').write_text(json.dumps(dict(passed=True,rom=name,local_versus=True,error_recovery=name=='BlockAttackNet'),indent=2)+'\n')
        a.close()
        print(name+': title, local gameplay, pause/title transition and applicable connection-error recovery OK')
    finally:
        proc.terminate();proc.wait(timeout=10)
