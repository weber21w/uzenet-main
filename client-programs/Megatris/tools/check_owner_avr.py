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
D = R / 'default/owner-network-test'
D.mkdir(exist_ok=True)
sys.path.insert(0, str(S / 'tools'))
from emulator_api import Api

def run(*args):
    return subprocess.check_output(list(map(str, args)), cwd=R, text=True)

emulator = Path(os.environ.get('UZEBOX_NETWORK_EMULATOR', str(R/'default/probe-emulator' if (R/'default/probe-emulator').exists() else S/'build/network-stack/emulator/cuzebox')))
if not emulator.exists():
    raise RuntimeError('Build SFA2 tools/check_network_stack.py fixture first')
symbols = {v[-1]: int(v[0], 16) for line in run('avr-nm', R/'default/MegatrisNet.elf').splitlines() if len(v := line.split()) == 3}
fields = ['phase', 'serial.phase', 'op', 'serial.pending', 'serial.tag', 'tx_length']
layout = ['offsetof(MT_Network,'+s+')' for s in fields]
layout += ['offsetof(union MT_Storage,online.transport)', 'offsetof(union MT_Storage,online.play)']
layout += ['offsetof(MT_Netplay,local_tick)', 'offsetof(MT_Netplay,state)', 'sizeof(struct fieldStruct)', 'offsetof(struct fieldStruct,garbageQueue)', 'offsetof(struct fieldStruct,rowBits)', 'offsetof(struct fieldStruct,surface)', 'offsetof(struct fieldStruct,topRow)', 'offsetof(struct fieldStruct,currBlock)', 'offsetof(struct fieldStruct,currBlockY)', 'offsetof(struct fieldStruct,lines)', 'offsetof(struct fieldStruct,gameOver)', 'offsetof(MT_Netplay,stage_count)', 'offsetof(MT_Netplay,remote_final)', 'offsetof(MT_Netplay,final_sent)']
(D/'layout.c').write_text('#include <stddef.h>\n#include "mt_network.c"\n#include "Megatris.c"\nconst unsigned short offsets[]={'+','.join(layout)+'};\n')
run('avr-gcc', '-mmcu=atmega644', '-Os', '-DVIDEO_MODE=1', '-DMEGATRIS_NET=1', '-DMODE1_FAST_VSYNC=1', '-DMAP_COMPRESSION=1', '-DMUSIC_ENGINE=STREAM', '-DSTREAM_MUSIC_RAM=0', '-DSONG_SPEED=0', '-DSOUND_MIXER=MIXER_TYPE_INLINE', '-DSOUND_CHANNEL_5_ENABLE=0', '-DF_CPU=28636360UL', '-fdata-sections',
    '-I'+str(R), '-I'+str(U/'kernel'), '-I'+str(F/'client'), '-I'+str(F/'include'), '-c', D/'layout.c', '-o', D/'layout.o')
run('avr-objcopy', '-O', 'binary', '-j', '.rodata.offsets', D/'layout.o', D/'layout.bin')
values = struct.unpack('<'+'H'*len(layout), (D/'layout.bin').read_bytes())
offsets = dict(zip(fields, values))
symbols.update({k.split('.lto_priv.')[0]:v for k,v in list(symbols.items()) if '.lto_priv.' in k})
symbols['net']=symbols['mtStorage']+values[len(fields)]
symbols['networkPlay']=symbols['mtStorage']+values[len(fields)+1]
frame_offset, state_offset, game_size, garbage_offset, rows_offset, surface_offset, tops_offset, piece_offset, y_offset, lines_offset, over_offset, hash_wait_offset, hash_checked_offset, hash_pending_offset = values[-14:]
run('avr-objcopy','-O','binary','-j','.text',R/'default/MegatrisNet.elf',D/'flash.bin')
flash=(D/'flash.bin').read_bytes()
expected_names=['LEE WEBER 12','PLAYER TWO  ']
expected_names[0]=expected_names[0].ljust(12)
expected_name_tiles=[b''.join(flash[symbols['fonts']+2*(ord(c)-32):symbols['fonts']+2*(ord(c)-32)+2] for c in name) for name in expected_names]
def verify_names(snapshot):
    for x,expected in zip((2,28),expected_name_tiles):
        pos=(symbols['vram']&4095)+2*(27*40+x)
        assert snapshot[pos:pos+24]==expected,('player name tilemap',x,snapshot[pos:pos+24].hex(),expected.hex())
fixture = (S/'tools/network_peer_fixture.c').read_text().replace('cfg[18]!=0x82', 'cfg[18]!=4').replace('history,3,1<<active,2', 'history,3,1<<active,4')
fixture = fixture.replace('if(uo_next(client+i,now,packet,dst)){', 'if((now%300u)<(i?220u:180u) && uo_next(client+i,now,packet,dst)){')
fixture=fixture.replace('uint8_t pads[8]={0};memcpy(pads+2*j,v->pads+2*j,2);','uint8_t pads[UR_PAD_MAX]={0};memcpy(pads+4*j,v->pads+4*j,4);')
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
final_seen = [False,False]
final_snap = [None,None]
cache=[None,None]
def value(i, key):
    if cache[i] is not None:return cache[i][(symbols["net"]+offsets[key])&4095]
    return apis[i].memory('SRAM', symbols['net']+offsets[key], 1)[0]
def frame(i):
    if cache[i] is not None:
        pos=(symbols["networkPlay"]+frame_offset)&4095
        return int.from_bytes(cache[i][pos:pos+2],"little")
    return int.from_bytes(apis[i].memory('SRAM', symbols['networkPlay']+frame_offset, 2), 'little')
def probe(i, extra=''):
    p = apis[i].command('NET_PROBE '+extra)
    assert not p['overrun'], (i,p)
    for b in p['tx']: lib.fixture_byte(i,b,now)
    return p
try:
    for i in range(2):
        directory = D/str(i)
        directory.mkdir(exist_ok=True)
        rom = directory/'MegatrisNet.uze'
        shutil.copy2(R/'default/MegatrisNet.uze', rom)
        with socket.socket() as sock:
            sock.bind(('127.0.0.1',0)); port=sock.getsockname()[1]
        (directory/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\n')
        log = (directory/'emulator.log').open('w');logs.append(log)
        p = subprocess.Popen([str(emulator),str(rom)], cwd=directory,
            env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy','SDL_RENDER_DRIVER':'software'}, stdout=log, stderr=log)
        procs.append(p)
        for _ in range(100):
            try: a=Api(port,False);a.sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);break
            except OSError: assert p.poll() is None;time.sleep(.1)
        else: raise RuntimeError('Emulator startup failed')
        apis.append(a)
        a.command('LOAD_ROM WAIT '+str(rom));a.frames(60)
        def press(mask):
            a.command(f'SET_INPUT 0 {mask} 4');a.frames(4)
            a.command('SET_INPUT 0 0 4');a.frames(4)
        # Exercise the AI member before reusing the union for real online play.
        for _ in range(4): press(32)
        for _ in range(5): press(128)
        press(8);a.frames(360)
        assert a.memory('SRAM',symbols['cpuMode'],1)==bytes([1])
        assert a.memory('SRAM',symbols['cpuSkill'],1)==bytes([9])
        press(8);press(16);press(8);a.frames(30)
        press(16);press(16)
        a.command('SET_INPUT 0 8 10');a.command(f'RUN_TO {symbols["MT_NetworkBegin"]//2}');a.wait()
        probe(i,'ON');a.command('STACK_PROBE CLEAR');a.command('STEP_INTO');a.wait()
        a.command('SET_INPUT 0 0 1')
        a.command(f'BREAK SET {symbols["MT_NetplayCaptureLocalInput"]//2}')
    round_ticks=[]
    for match in range(2):
        final_seen=[False,False];cache=[None,None]
        injected=[False,False]
        for field in range(6500):
            now += 17
            for i,a in enumerate(apis):
                keys=16 if field>80 and field%24<8 else 0
                if cache[i] is not None:
                    base=symbols['fields']&4095
                    if cache[i][base+over_offset] or cache[i][base+game_size+over_offset]: keys=0
                a.command(f'SET_INPUT 0 {keys} 1');a.frames(1)
                cache[i]=a.memory('SRAM',0,4096)
                if (a.command('READ_REGS')['pc']&0x7fff)==symbols['MT_NetplayCaptureLocalInput']//2:
                    tick=frame(i)
                    a.command('BREAK CLEAR ALL');a.command('STEP_INTO');a.wait()
                    a.command(f'BREAK SET {symbols["MT_NetplayCaptureLocalInput"]//2}')
                if value(i,'phase')==4 and not injected[i]:
                    # Identical authored four-row clear, before either owner has
                    # stepped. Subsequent garbage generation/acceptance is real.
                    base=symbols['fields']
                    for offset,data in ((0,[3,0]),(piece_offset,[5]),(y_offset,[18]),
                         (rows_offset+18*2,[255,3]*4),(surface_offset+18*10,[6]*40),(tops_offset,[18]*10)):
                        a.command(f'WRITE_MEM SRAM {(base+offset)&65535} '+' '.join(map(str,data)))
                    injected[i]=True
                probe(i)
                if value(i,'serial.phase')==3 and not ack[i]: probe(i,'ACK 1');ack[i]=field+3
                if ack[i] and field>=ack[i] and not entered[i]:
                    probe(i,'ACK 0');probe(i,'RX '+' '.join(map(str,record(0x80,[85,78,4,2,255,1,0,7,6,40]))));entered[i]=True
                assert not (entered[i] and injected[i] and value(i,'phase')==0),(i,field,'unexpected session exit')
                if value(i,'phase')==6:
                    (D/f'failure-{i}.json').write_text(json.dumps(dict(field=field,
                        state={k:value(i,k) for k in fields},frame=frame(i),
                        play=cache[i][symbols['networkPlay']&4095:(symbols['networkPlay']&4095)+90].hex(),
                        transport=cache[i][symbols['net']&4095:symbols['networkPlay']&4095].hex()),indent=2))
                assert value(i,'phase')!=6,(i,field,{k:value(i,k) for k in fields},frame(i))
                if value(i,'phase')==5: verify_names(cache[i])
                if value(i,'phase')==5: assert cache[i][(symbols['networkPlay']+state_offset)&4095]<2,(i,field,'protocol failure')
                snap=cache[i][symbols['fields']&4095:(symbols['fields']&4095)+game_size*2]
                attack_seen |= snap[game_size+garbage_offset]>0
            lib.fixture_poll(now)
            for i in range(2):
                data=[]
                while (b:=lib.fixture_take(i))>=0:data.append(b)
                if data:
                    if i==0 and frame(i)>40 and not dropped:dropped=True
                    else:probe(i,'RX '+' '.join(map(str,data)))
            if field%100==0:print('AVR fields',field,'owner ticks',[frame(i) for i in range(2)],'attack',attack_seen,flush=True)
            for i,a in enumerate(apis):
                snap=cache[i][symbols['fields']&4095:(symbols['fields']&4095)+game_size*2]
                def flag(off):return cache[i][(symbols['networkPlay']+off)&4095]
                final_seen[i]=bool(injected[i] and value(i,'phase')==5 and (snap[over_offset] or snap[game_size+over_offset]) and not flag(state_offset) and flag(hash_checked_offset) and not flag(hash_wait_offset) and flag(hash_pending_offset) and not value(i,'tx_length'))
                final_snap[i]=snap
            if all(final_seen):break
        assert dropped and attack_seen and all(final_seen),(attack_seen,final_seen)
        assert final_snap[0]==final_snap[1],'Final boards differ'
        round_ticks.append([frame(i) for i in range(2)])
        if match==0:
            for i,a in enumerate(apis):
                a.command('BREAK CLEAR ALL');a.command('SET_INPUT 0 0 20');a.frames(20)
                a.command(f'BREAK SET {symbols["MT_NetworkBegin"]//2}')
                a.command('SET_INPUT 0 256 4');a.frames(4)
                a.command('SET_INPUT 0 0 4');a.frames(4)
                assert (a.command('READ_REGS')['pc']&0x7fff)==symbols['MT_NetworkBegin']//2,('CONTINUE did not reconnect',a.command('READ_REGS')['pc'])
                probe(i,'ON');a.command('STEP_INTO');a.wait();a.command('BREAK CLEAR ALL')
                a.command('SET_INPUT 0 0 1')
                a.command(f'BREAK SET {symbols["MT_NetplayCaptureLocalInput"]//2}')
            lib.fixture_reset();ack=[0,0];entered=[False,False]
    stacks=[a.command('STACK_PROBE') for a in apis]
    gaps=[s['minimum_sp']+1-(symbols['__bss_end']&65535) for s in stacks]
    assert min(gaps)>64,gaps
    owner_ticks=[frame(i) for i in range(2)]
    for player,a in enumerate(apis):
        a.command('BREAK CLEAR ALL')
        def press(mask):
            a.command(f'SET_INPUT 0 {mask} 4');a.frames(4)
            a.command('SET_INPUT 0 0 4');a.frames(4)
        a.command('SET_INPUT 0 0 20');a.frames(360 if player else 20)
        # Move+confirm only navigates; then QUIT returns to title.
        press(32|256);assert a.memory('SRAM',symbols['networkMode'],1)==bytes([1])
        press(256);a.frames(30)
        assert a.memory('SRAM',symbols['networkMode'],1)==bytes([0])
        press(32);press(32);press(8);a.frames(360)
        assert a.memory('SRAM',symbols['cpuMode'],1)==bytes([1])
        assert a.memory('SRAM',symbols['cpuSkill'],1)==bytes([9])
    report=dict(player_names_verified=True,cpu_online_cpu_transition=True,passed=True,owner_ticks=owner_ticks,round_ticks=round_ticks,continue_verified=True,lost_reply_recovered=dropped,
                uart_overruns=0,stack_gap=gaps,baud=115200,garbage_attack_tested=attack_seen,final_result_verified=True,quit_verified=True,hardware_tested=False)
    (D/'results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report),flush=True)
finally:
    for a in apis:a.close()
    for p in procs:
        p.terminate()
        try:p.wait(timeout=5)
        except subprocess.TimeoutExpired:p.kill();p.wait()
    for log in logs:log.close()

