"""Capture the actual SPI mailbox and candidate renderer in a native AVR app.

This preview is not an expanded bootloader and does not simulate a ROM flash.
It runs the same bar.s/graphics.s code used in the size-measurement candidate.
"""
import hashlib
import json
from pathlib import Path
import shutil
import socket
import subprocess
import time
from PIL import Image
root=Path(__file__).resolve().parent
out=root/'build/emulator';out.mkdir(exist_ok=True)
for source,name in ((root.parent/'default/emulator-romlist/cuzebox','cuzebox'),
                    (root.parent/'default/Bootloader5.hex','Bootloader.hex'),
                    (root.parent/'theme-editor/build/UZENET.UZE','UZENET.UZE'),
                    (root/'build/BARDEMO.UZE','BARDEMO.UZE')):
    shutil.copy2(source,out/name)
for name in ('coderom.bin','eeprom.bin'):(out/name).unlink(missing_ok=True)
(out/'config.cfg').write_text('ResidentBootloader=1\nResidentBootloaderFile=Bootloader.hex\nSdTimingPreset=3\n')
symbols={p[2]:int(p[0],16)&65535 for line in subprocess.check_output(['avr-nm','-n',str(root/'build/demo.elf')],text=True).splitlines() if len(p:=line.split())==3}
with (out/'emulator.log').open('wb') as log:
    proc=subprocess.Popen([str(out/'cuzebox'),'--headless','--unthrottled','--paused','--api-port','23998','--config','config.cfg'],cwd=out,stdout=log,stderr=log)
    try:
        for _ in range(60):
            try:sock=socket.create_connection(('127.0.0.1',23998),timeout=.5);break
            except OSError:time.sleep(.1)
        else:raise RuntimeError('emulator API did not start')
        sock.settimeout(60);stream=sock.makefile('rb');stream.readline()
        def cmd(command):
            sock.sendall((command+'\n').encode());reply=json.loads(stream.readline())
            assert reply.get('ok'),reply
            return reply
        def read(address,length,kind='SRAM'):
            return b''.join(bytes(cmd(f'READ_MEM {kind} {address+i} {min(256,length-i)}')['values']) for i in range(0,length,256))
        def value(name):return read(symbols[name],1)[0]
        def frames(n=60):
            target=cmd('GET_FRAME')['frame']+n
            cmd(f'RUN_FRAMES {n}');cmd(f'WAIT_FRAME {target} 300')
        def press(mask):cmd(f'SET_INPUT 0 {mask} 5');frames()
        def check():
            row,height,width=value('demo_row'),value('demo_height'),value('demo_width')
            assert not value('demo_error') and not value('bar_pending')
            assert value('bar_row')==row
            descriptor=read(0x1FF00,29,'SPIRAM')
            assert descriptor[:3]==bytes([0,ord('R'),row]), ('marker not consumed',descriptor)
            assert read(symbols['progress_tile'],16)==descriptor[5:21]
            assert read(symbols['linecol']+row*8,8)==bytes([255]*height+[0]*(8-height))
            assert read(symbols['pal_fg']+15,1)==descriptor[3:4]
            assert read(symbols['pal_bg']+15,1)==descriptor[4:5]
            assert read(symbols['vram']+row*38,38)==bytes([123]*width+[124]*(38-width))
            return {'row':row,'height':height,'filled_cells':width,'mailbox':descriptor.hex()}
        def capture(name):
            cmd('SCREENSHOT '+str(out/(name+'.bmp')))
            Image.open(out/(name+'.bmp')).save(out/(name+'.png'))
        frames(400)
        checks=[check()];capture('bar-diagonal')
        press(256);checks.append(check());capture('bar-dotted')
        press(256);checks.append(check());capture('bar-solid')
        press(1);checks.append(check())
        assert value('demo_height')==8
        press(1);checks.append(check());capture('bar-one-line')
        assert value('demo_height')==1
        for _ in range(6):press(1)
        press(256);press(2048);checks.append(check());capture('bar-moved')
        assert value('demo_row')==22
        press(8);frames(120);press(8)
        checks.append(check());assert checks[-1]['filled_cells']!=19
        report={'kind':'Native application preview; not a bootloader flash',
                'bootloader_sha256':hashlib.sha256((out/'Bootloader.hex').read_bytes()).hexdigest(),
                'demo_sha256':hashlib.sha256((out/'BARDEMO.UZE').read_bytes()).hexdigest(),
                'verified':'Real emulated SPI publication/consumption at 0x1FF00, shared candidate reader/drawing code, 3 textures, heights 1/7/8, position changes and advancing progress; no display-memory injection.',
                'samples':checks}
        (out/'validation.json').write_text(json.dumps(report,indent=2)+'\n')
        print(json.dumps(report,indent=2),flush=True)
        cmd('QUIT');proc.wait(timeout=5)
    finally:
        if proc.poll() is None:proc.terminate();proc.wait(timeout=5)
