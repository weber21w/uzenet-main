"""Check installer launch from startup and Tools, without erase confirmation.
No physical SD, ESP, ISP or network server is used.
"""
import argparse
import struct
import socket
import subprocess
import sys
import time
from pathlib import Path

p=argparse.ArgumentParser()
for name in ('emulator','api-tools','bootloader','bundle','output'):
    p.add_argument('--'+name,type=Path,required=True)
p.add_argument('--from-tools',action='store_true')
p.add_argument('--cancel-install',action='store_true')
p.add_argument('--confirm-install',action='store_true')
a=p.parse_args();sys.path.insert(0,str(a.api_tools))
assert not(a.cancel_install and a.confirm_install)
from cuzebox_api import CUzeBoxApi
a.output.mkdir(parents=True,exist_ok=True)
with socket.socket() as probe:
    probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
log=(a.output/'emulator.log').open('w')
process=subprocess.Popen([str(a.emulator.resolve()),'--headless','--unthrottled','--paused','--api-port',str(port)],
    cwd=a.output,stdout=log,stderr=log)
client=CUzeBoxApi(port=port,timeout=20)
def command(text):
    result=client.command(text);assert result.get('ok'),(text,result);return result
def run(frames):
    command(f'RUN_FRAMES {frames}');deadline=time.monotonic()+90
    while command('GET_STATE')['run_frames_remaining']:
        assert time.monotonic()<deadline;time.sleep(.1)
def press(mask):command(f'SET_INPUT 0 {mask} 4');run(10)
def ram():return b''.join(bytes(command(f'READ_MEM SRAM {n} 256')['values']) for n in range(0,4096,256))
def shot(name):command('SCREENSHOT '+str((a.output/(name+'.png')).resolve()))
try:
    client.wait_ready(15)
    command('EMU_SET resident_bootloader 1')
    command('EMU_SET resident_bootloader_file '+str(a.bootloader.resolve()))
    command('EMU_SET frame_limiter 0');command('EMU_SET fast_flash 1')
    command('SERIAL_SET ROUTE 1');command('SERIAL_SET ESP_MODEL 1');command('SERIAL_SET AT_FIRMWARE 0')
    command('LOAD_ROM WAIT '+str(a.bundle.resolve()));run(600)
    for _ in range(100):
        if b'Install UzeNet firmware' in ram():break
        run(60)
    else:raise AssertionError('Startup installer prompt unavailable')
    shot('startup-install');original=bytes(command('READ_MEM FLASH 61440 256')['values'])
    if a.from_tools:
        press(1)
        assert b'Draft:' in ram()
        for _ in range(11):press(32)
        assert b'Install Uzenet FW' in ram()
        shot('tools-install')
    offset=61952+512+3145728+393216
    expected=a.bundle.read_bytes()[offset+512:offset+640]
    press(256)
    for _ in range(60):
        run(60)
        if b'Check UN_TOOL.UZE' in ram() or b'Loader:' in ram():
            shot('launch-failed');raise AssertionError('Installer launch failed: Check UN_TOOL.UZE on SD')
        if bytes(command('READ_MEM FLASH 0 128')['values'])==expected and command('READ_REGS')['pc']<30720:
            if b'PA7 / PD3 boot' in ram() or b'Working...' in ram() or b'Firmware installation result' in ram() or b'Offline install' in ram():break
    else:
        shot('installer-wait');print(command('READ_REGS'))
        raise AssertionError('Installer helper did not reach preflight/result')
    shot('installer-launched')
    assert bytes(command('READ_MEM FLASH 61440 256')['values'])==original
    if a.cancel_install or a.confirm_install:
        for _ in range(180):
            if b'Setup 2/5: Ready to install' in ram():break
            run(60)
            if bytes(command('READ_MEM FLASH 0 128')['values'])!=expected:
                shot('unexpected-program-change');raise AssertionError('AVR program changed before erase confirmation')
            if b'Firmware installation result' in ram():
                shot('preflight-failed');raise AssertionError('Installer stopped before erase confirmation')
        else:
            shot('confirmation-missing');raise AssertionError('No erase confirmation')
        run(120);assert b'Setup 2/5: Ready to install' in ram()
        assert not list(a.output.glob('*.esp-flash.bin')),'ESP flash mutated before confirmation'
        shot('erase-confirmation')
        if a.cancel_install:
            press(1)
            for _ in range(30):
                run(60)
                if b'NO FLASH CHANGES' in ram() and b'Cancelled' in ram():break
            else:
                shot('cancel-result-missing');raise AssertionError('Cancellation result did not appear')
            assert b'NO FLASH CHANGES' in ram() and b'Cancelled' in ram()
            assert not list(a.output.glob('*.esp-flash.bin'))
            shot('cancel-unchanged')
            print('PASS: installer waits at Setup 2/5; fresh B cancels; no ESP flash file/erase/write')
        else:
            press(256)
            for _ in range(900):
                run(60)
                if b'SUCCESS: runtime UzeNet firmware verified' in ram():break
                if b'Firmware installation result' in ram() and b'SUCCESS' not in ram():
                    shot('installation-failed');raise AssertionError('Simulated firmware installation failed')
            else:
                shot('installation-timeout');raise AssertionError('Simulated installation timed out')
            run(120);assert b'SUCCESS: runtime UzeNet firmware verified' in ram()
            shot('verified-installation')
            flashfiles=list(a.output.glob('*.esp-flash.bin'));assert len(flashfiles)==1
            saved=flashfiles[0].read_bytes();bundle=a.bundle.read_bytes()
            image_size=struct.unpack_from('<I',bundle,61952+16)[0]
            assert saved[:8]==b'CUEROM01' and saved[16:16+image_size]==bundle[61952+512:61952+512+image_size]
            press(256)
            for _ in range(90):
                run(60)
                if b'Setup 3/5: Connect to WiFi' in ram():break
            else:
                shot('wifi-step-missing');raise AssertionError('Guided WiFi step did not appear')
            shot('guided-wifi-step')
            print('PASS: fresh A permits exact simulated ESP image install; runtime verified; fresh A continues to guided WiFi Setup 3/5')
    else:
        print('PASS: installer launched from '+('Tools' if a.from_tools else 'initial status screen')+'; no ESP erase/write confirmation sent; bootloader unchanged')

finally:
    try:command('QUIT')
    except Exception:pass
    client.close()
    try:process.wait(timeout=5)
    except subprocess.TimeoutExpired:process.terminate();process.wait(timeout=5)
    log.close()
