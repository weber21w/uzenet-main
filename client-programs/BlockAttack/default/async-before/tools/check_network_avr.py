"""Two actual AVR ROMs and real firmware endpoints; private simulated radio.
Uses the existing SFA2 timed-UART emulator fixture. Does not contact a server.
"""
import ctypes as C
import json
import os
from pathlib import Path
import shutil
import socket
import struct
import subprocess
import sys
import time

R = Path(__file__).resolve().parents[1]
U = Path(os.environ.get('UZEBOX_ROOT', str(R.parents[2] / 'uzebox-master')))
F = Path(os.environ.get('UZENET_FIRMWARE', str(R.parents[1] / 'custom-firmware')))
S = U / 'demos/SFA2'
D = R / 'default/network-test'
D.mkdir(exist_ok=True)
sys.path.insert(0, str(S / 'tools'))
from emulator_api import Api

def run(*args):
    return subprocess.check_output(list(map(str, args)), cwd=R, text=True)

emulator = S / 'build/network-stack/emulator/cuzebox'
if not emulator.exists():
    raise RuntimeError('Build SFA2 tools/check_network_stack.py fixture first')
symbols = {v[-1]: int(v[0], 16) for line in run('avr-nm', R/'default/BlockAttackNet.elf').splitlines() if len(v := line.split()) == 3}
fields = ['phase', 'serial.phase', 'op', 'serial.pending', 'serial.tag']
layout = ['offsetof(BA_Network,'+s+')' for s in fields]
layout += ['offsetof(BA_Netplay,simulation_frame)', 'offsetof(BA_Netplay,state)', 'sizeof(BA_Versus)',
           'offsetof(BA_Versus,p2)+offsetof(BA_Game,next_garbage_number)']
(D/'layout.c').write_text('#include <stddef.h>\n#include "ba_network.c"\nconst unsigned short offsets[]={'+','.join(layout)+'};\n')
run('avr-gcc', '-mmcu=atmega644', '-Os', '-DVIDEO_MODE=3', '-DMAX_SPRITES=0', '-DF_CPU=28636360UL', '-fdata-sections',
    '-I'+str(R), '-I'+str(U/'kernel'), '-I'+str(F/'client'), '-I'+str(F/'include'), '-c', D/'layout.c', '-o', D/'layout.o')
run('avr-objcopy', '-O', 'binary', '-j', '.rodata.offsets', D/'layout.o', D/'layout.bin')
values = struct.unpack('<'+'H'*len(layout), (D/'layout.bin').read_bytes())
offsets = dict(zip(fields, values))
frame_offset, state_offset, game_size, garbage_offset = values[-4:]
fixture = (S/'tools/network_peer_fixture.c').read_text().replace('cfg[18]!=0x82', 'cfg[18]!=1').replace('history,3,1<<active,2', 'history,3,1<<active,1')
fixture = fixture.replace('if(uo_next(client+i,now,packet,dst)){', 'if((now%300u)<(i?220u:180u) && uo_next(client+i,now,packet,dst)){')
(D/'peer.c').write_text(fixture)
run('cc', '-std=c99', '-O2', '-Wall', '-Wextra', '-Werror', '-fPIC', '-shared', '-I'+str(F/'include'),
    *[F/'src'/('un_'+n+'.c') for n in ('wire','endpoint','services','game','client','direct','relay','pace','oob')],
    F/'tests/relay_crypto.c', D/'peer.c', '-lcrypto', '-o', D/'peer.so')
lib = C.CDLL(str(D/'peer.so'))
lib.fixture_reset()

def record(kind, payload):
    data = bytes([kind])+bytes(payload)
    crc = 0
    for b in data:
        crc ^= b
        for _ in range(8): crc = ((crc<<1)^(7 if crc&128 else 0))&255
    return bytes([126])+b''.join(bytes([125,b^32]) if b in (125,126) else bytes([b]) for b in data+bytes([crc]))+bytes([126])

apis, procs, logs = [], [], []
ack, entered = [0,0], [False,False]
seen, compared = [{},{}], set()
now = 0
dropped = False
attack_seen = False
def value(i, key):
    return apis[i].memory('SRAM', symbols['net']+offsets[key], 1)[0]
def frame(i):
    return int.from_bytes(apis[i].memory('SRAM', symbols['ba_netplay']+frame_offset, 2), 'little')
def probe(i, extra=''):
    p = apis[i].command('NET_PROBE '+extra)
    assert not p['overrun'], (i,p)
    for b in p['tx']: lib.fixture_byte(i,b,now)
    return p
try:
    for i in range(2):
        directory = D/str(i)
        directory.mkdir(exist_ok=True)
        rom = directory/'BlockAttackNet.uze'
        shutil.copy2(R/'default/BlockAttackNet.uze', rom)
        with socket.socket() as sock:
            sock.bind(('127.0.0.1',0)); port=sock.getsockname()[1]
        (directory/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\n')
        log = (directory/'emulator.log').open('w');logs.append(log)
        p = subprocess.Popen([str(emulator),str(rom)], cwd=directory,
            env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy','SDL_RENDER_DRIVER':'software'}, stdout=log, stderr=log)
        procs.append(p)
        for _ in range(100):
            try: a=Api(port,False);break
            except OSError: assert p.poll() is None;time.sleep(.1)
        else: raise RuntimeError('Emulator startup failed')
        apis.append(a)
        a.command('LOAD_ROM WAIT '+str(rom));a.frames(60)
        a.command('SET_INPUT 0 32 4');a.frames(4)
        a.command('SET_INPUT 0 0 4');a.frames(4)
        a.command('SET_INPUT 0 8 10');a.command(f'RUN_TO {symbols["BA_NetworkBegin"]//2}');a.wait()
        probe(i,'ON');a.command('STACK_PROBE CLEAR');a.command('STEP_INTO');a.wait()
        a.command('SET_INPUT 0 0 1')
        a.command(f'BREAK SET {symbols["BA_NetplayCaptureLocalInput"]//2}')
    for field in range(3600):
        now += 17
        for i,a in enumerate(apis):
            keys = (64 if (field//30+i)%2 else 128)
            if field%31==0: keys |= 256  # swap (SNES A)
            if field%47==0: keys |= 16
            if field%53==0: keys |= 32
            a.command(f'SET_INPUT 0 {keys} 1');a.frames(1)
            if (a.command('READ_REGS')['pc']&0x7fff)==symbols['BA_NetplayCaptureLocalInput']//2:
                tick = frame(i)
                if tick and tick not in seen[i]:
                    if tick == 180:
                        # Identical authored six-panel clear earns a real attack.
                        for col in range(6):
                            a.command(f'WRITE_MEM SRAM {(symbols["ba_vs"]+2*(col*30+1))&65535} 1 0')
                    snap = a.memory('SRAM',symbols['ba_vs'],game_size)
                    attack_seen |= int.from_bytes(snap[garbage_offset:garbage_offset+2], 'little') > 10
                    seen[i][tick] = snap
                    if tick in seen[i^1]:
                        other = seen[i^1][tick]
                        assert snap==other, (field,tick,[n for n,(x,y) in enumerate(zip(snap,other)) if x!=y][:20])
                        compared.add(tick)
                a.command('BREAK CLEAR ALL');a.command('STEP_INTO');a.wait()
                a.command(f'BREAK SET {symbols["BA_NetplayCaptureLocalInput"]//2}')
            probe(i)
            if value(i,'serial.phase')==3 and not ack[i]: probe(i,'ACK 1');ack[i]=field+3
            if ack[i] and field>=ack[i] and not entered[i]:
                probe(i,'ACK 0');probe(i,'RX '+' '.join(map(str,record(0x80,[85,78,4,2,255,1,0,7,6,40]))));entered[i]=True
            assert value(i,'phase')!=6, (i,field,{k:value(i,k) for k in fields},frame(i))
        lib.fixture_poll(now)
        for i in range(2):
            data=[]
            while (b:=lib.fixture_take(i))>=0: data.append(b)
            if data:
                if i==0 and frame(i)>40 and not dropped: dropped=True
                else: probe(i,'RX '+' '.join(map(str,data)))
        if field%100==0:
            print('AVR fields',field,'frames',[frame(i) for i in range(2)],'compared',len(compared),
                  'phases',[[value(i,k) for k in fields[:4]] for i in range(2)],flush=True)
        if len(compared)>=600: break
    assert dropped and len(compared)>=600 and attack_seen, (len(compared),attack_seen)
    stacks=[a.command('STACK_PROBE') for a in apis]
    gaps=[s['minimum_sp']+1-(symbols['__bss_end']&65535) for s in stacks]
    assert min(gaps)>0,gaps
    report=dict(passed=True,compared_game_frames=len(compared),lost_reply_recovered=dropped,
                uart_overruns=0,stack_gap=gaps,baud=115200,garbage_attack_tested=attack_seen,hardware_tested=False)
    (D/'results.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report),flush=True)
finally:
    for a in apis: a.close()
    for p in procs:
        p.terminate()
        try: p.wait(timeout=5)
        except subprocess.TimeoutExpired: p.kill();p.wait()
    for log in logs: log.close()
