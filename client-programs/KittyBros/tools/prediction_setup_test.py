"""Exercise AVR online delay-query setup, fragmented replies and raster restore.

Injects test endpoint state and UART ring bytes into emulator SRAM; this is not
a physical ESP or baud/flow-control measurement. Does not modify ROM or I/O.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import socket
import struct
import subprocess
import sys
import time
sys.dont_write_bytecode=True
root=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('emulator',type=Path)
a=p.parse_args(); exe=a.emulator.resolve()
sys.path.insert(0,str(exe.parent/'tools'))
from cuzebox_api import CUzeBoxApi
out=root/'build/prediction-setup'; out.mkdir(parents=True,exist_ok=True)
(out/'config.cfg').write_text('ApiServer=0\nFrameRateLimiter=0\n')
listing=(root/'default/KittyBros.lss').read_text()
main=re.search(r'^[0-9a-f]+ <main>:\n(.*?)(?=^[0-9a-f]+ <)',listing,re.M|re.S)[1]
ins=list(re.finditer(r'^\s*([0-9a-f]+):\s+(?:[0-9a-f]{2} )+\s*(.*)$',main,re.M))
wait=next(i for i,m in enumerate(ins) if '<WaitVsync>' in m[2])
start=int(ins[wait+1][1],16)//2
render=[m for m in ins if '<renderFrame>' in m[2]][-1]
tails={int(m[1],16)//2 for m in re.finditer(r'(?:rjmp|jmp).*?; 0x([0-9a-f]+) <main\+',main[render.start():]) if int(m[1],16)<start*2}
assert len(tails)==1; end=tails.pop()
with socket.socket() as s: s.bind(('127.0.0.1',0)); port=s.getsockname()[1]
process=subprocess.Popen([str(exe),'--headless','--paused','--api-port',str(port)],cwd=out,
    env=dict(os.environ,SDL_VIDEODRIVER='invalid-headless-test',SDL_AUDIODRIVER='invalid-headless-test'),
    stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,creationflags=subprocess.CREATE_NO_WINDOW)
c=CUzeBoxApi(port=port); symbols={}; reports=[]
def cmd(text):
    r=c.command(text); assert r.get('ok'),(text,r); return r
def addr(name):
    if name not in symbols: symbols[name]=cmd('READ_SYMBOL '+name)['addr']
    return symbols[name]
def read(name,n=1): return bytes(cmd(f'READ_MEM SRAM {addr(name)} {n}')['values'])
def write(name,data):
    if isinstance(data,int): data=bytes([data])
    cmd(f'WRITE_MEM SRAM {addr(name)} '+' '.join(map(str,data)))
def run_to(pc):
    cmd('STEP_INTO')
    cmd(f'RUN_TO {pc}'); limit=time.monotonic()+15
    while time.monotonic()<limit:
        if cmd('GET_STATE')['paused']:
            assert cmd('READ_REGS')['pc']&0x7fff==pc; return
        time.sleep(.001)
    raise AssertionError('AVR breakpoint timeout')
def wire(body):
    crc=0
    for b in body:
        crc^=b
        for _ in range(8): crc=((crc<<1)^(7 if crc&128 else 0))&255
    result=bytearray([126])
    for b in body+bytes([crc]):
        if b in (125,126): result.extend([125,b^32])
        else: result.append(b)
    result.append(126); return result
try:
    c.wait_ready(15)
    cmd(f'LOAD_ROM WAIT {root/"default/KittyBros.uze"}')
    cmd(f'LOAD_SYMBOLS {root/"default/KittyBros.elf"}')
    cmd('RUN_FRAMES 360'); c.wait_run_complete(timeout=30)
    # Enter Uzenet normally so the production bootstrap enables the UART.
    for _ in range(3):
        cmd('SET_INPUT 0 32 2'); cmd('RUN_FRAMES 3'); c.wait_run_complete()
        cmd('CLEAR_INPUT 0'); cmd('RUN_FRAMES 3'); c.wait_run_complete()
    cmd('SET_INPUT 0 8 2'); cmd('RUN_FRAMES 4'); c.wait_run_complete(); cmd('CLEAR_INPUT 0')
    for delay in (1,2,3,4,8):
        write('kittyTransportMode',0)
        run_to(start)
        net=bytearray(72); net[34:38]=bytes([6,1,7,9]); net[42:45]=bytes([4,1,4]); net[61]=3
        struct.pack_into('<H',net,55,int.from_bytes(read('vsync_counter',2),'little')*17&65535)
        write('kittyTransport',net); write('kittyTransportMode',2); write('mode',4)
        write('uart_rx_head',0); write('uart_rx_tail',0)
        run_to(end)
        assert read('render_lines_count')==bytes([8])
        state=read('kittyTransport',72); assert state[60]==1
        body=bytearray([0xb1,state[38],0x80]+[0]*20)
        body[3]=4; body[6]=8; body[7]=15; body[10]=delay
        body[11:23]=bytes([125,126]*6) # An escaped response larger than RX capacity.
        encoded=wire(body); assert len(encoded)>31
        for at in range(0,len(encoded),20):
            chunk=encoded[at:at+20]
            write('uart_rx_tail',0); write('uart_rx_buf',chunk); write('uart_rx_head',len(chunk))
            run_to(end)
            if at+20<len(encoded): assert read('render_lines_count')==bytes([8])
        assert read('render_lines_count')==bytes([208]), (delay,list(read('kittyTransport',72)),list(read('uart_rx_head')),list(read('uart_rx_tail')))
        expected=bytes([1 if delay<=4 else 5])
        for _ in range(6):
            if read('mode')==expected: break
            run_to(end)
        assert read('mode')==expected, (delay,read('mode'),list(read('kittyTransport',72)))
        if delay<=4: assert read('kittyTransport',72)[64:66]==bytes([delay,delay])
        reports.append(dict(delay=delay,encoded_bytes=len(encoded),accepted=delay<=4,raster_restored=True))
    result=dict(rom_sha256=hashlib.sha256((root/'default/KittyBros.uze').read_bytes()).hexdigest(),scenarios=reports)
    (out/'results.json').write_text(json.dumps(result,indent=2)+'\n')
    print('PASS: AVR negotiated delays 1..4, oversized escaped/fragmented status, invalid delay rejection and full raster restoration')
finally:
    c.close(); process.terminate(); process.wait(timeout=10)
