"""Check menu, embedded importer launch, missing-file error and return in CUzeboxEX.
No physical SD, ESP, ISP or network server is used.
"""
import argparse
import socket
import subprocess
import sys
import time
from pathlib import Path

p=argparse.ArgumentParser()
for name in ('emulator','api-tools','bootloader','bundle','output'):
    p.add_argument('--'+name,type=Path,required=True)
a=p.parse_args();sys.path.insert(0,str(a.api_tools))
from cuzebox_api import CUzeBoxApi
a.output.mkdir(parents=True,exist_ok=True)
with socket.socket() as probe:
    probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
log=(a.output/'emulator.log').open('w')
process=subprocess.Popen([str(a.emulator.resolve()),'--headless','--paused','--api-port',str(port)],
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
    command('LOAD_ROM WAIT '+str(a.bundle.resolve()));run(600)
    for _ in range(80):
        press(1)
        if b'Draft:' in ram():break
        run(60)
    else:raise AssertionError('Tools menu unavailable')
    assert b'1 of 28' in ram()
    for _ in range(27):press(32)
    assert b'Import SSL.CRT from SD' in ram() and b'28 of 28' in ram()
    shot('import-menu');press(256)
    for _ in range(60):
        run(60)
        if b'SSL.CRT not found in SD root' in ram():break
    else:raise AssertionError('Bundled importer did not show missing-file error')
    shot('missing-file');press(256)
    for _ in range(80):
        if b'Draft:' in ram():break
        run(60)
        if b'Draft:' in ram():break
        press(1)
    else:raise AssertionError('Importer did not return to main tool')
    shot('import-return')
    print('PASS: final bundled AVR menu, embedded importer, missing SSL.CRT and return; no physical hardware used')
finally:
    try:command('QUIT')
    except Exception:pass
    client.close()
    try:process.wait(timeout=5)
    except subprocess.TimeoutExpired:process.terminate();process.wait(timeout=5)
    log.close()
