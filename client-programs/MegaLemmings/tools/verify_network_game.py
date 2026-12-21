#!/usr/bin/env python3
"""Two actual AVR games against the shared ESP endpoint and timed UART fixture.

Run in WSL. --emulator needs SFA2's private NET_PROBE/STACK_PROBE build.
The endpoint uses an in-process peer link here; no public Room is contacted.
"""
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
import fcntl
from emulator_api import Api
from avr_model import AVR

root=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--firmware',type=Path,default=Path('/mnt/c/uzenet-master/custom-firmware'))
p.add_argument('--emulator',type=Path,default=Path('/mnt/c/uzebox-master/demos/SFA2/build/network-stack/emulator/cuzebox'))
p.add_argument('--steps',type=int,default=300)
p.add_argument('--finish',action='store_true',help='Run until the natural results screen')
p.add_argument('--disconnect',action='store_true',help='Drop the peer after the comparison budget')
p.add_argument('--preview-check',action='store_true',help='Observe a successful draw-only preview on both AVRs')
p.add_argument('--report',default='game-results.json')
a=p.parse_args();out=root/'default/network-validation';out.mkdir(exist_ok=True)
lock=(out/'.integration.lock').open('w')
fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
(out/a.report).write_text('{"passed":false}\n')
sym={v[-1]:int(v[0],16) for line in (out/'MEGALEMM.sym').read_text().splitlines() if len(v:=line.split())==3}
if a.preview_check:
    entry=next(v for k,v in sym.items() if k.startswith('previewWalker'))
    returns=[(pc+size)//2 for pc,(size,op,_,target) in AVR(None).code.items() if op in ('call','rcall') and target==entry]
    assert len(returns)==1,returns
    preview_return=returns[0]
sources=[a.firmware/'src'/('un_'+n+'.c') for n in ('wire','endpoint','services','game','client','direct','relay','pace','oob')]
libpath=out/'peer.so'
subprocess.run(['cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-fPIC','-shared',
    '-I'+str(a.firmware/'include'),*map(str,sources),str(a.firmware/'tests/relay_crypto.c'),
    str(root/'tools/network_peer_fixture.c'),'-lcrypto','-o',str(libpath)],check=True)
lib=C.CDLL(str(libpath));lib.fixture_reset()
apis=[];processes=[];logs=[];steps=[0,0];seen=[{},{}];ack=[0,0];entered=[False,False]
now=0;matched=0;dropped=False;burst=False;slow_until=0;assignments=[False,False];load_stacks=[]
preview_seen=[False,False]

def read(i,name,n=1):return apis[i].memory('SRAM',sym[name],n)
def put(i,address,data):apis[i].command(f'WRITE_MEM SRAM {address&4095} '+' '.join(map(str,data)))
def probe(i,cmd=''):
    v=apis[i].command('NET_PROBE '+cmd)
    assert not v['overrun'],('UART overrun',i,v)
    for byte in v['tx']:lib.fixture_byte(i,byte,now)
    return v
def crc(data):
    v=0
    for b in data:
        v^=b
        for _ in range(8):v=((v<<1)^(7 if v&128 else 0))&255
    return v
def record(kind,payload):
    v=bytes([kind])+bytes(payload);v+=bytes([crc(v)])
    return bytes([126])+b''.join(bytes([125,b^32]) if b in (125,126) else bytes([b]) for b in v)+bytes([126])
def state(i,tick):
    fields=[('spawned',1),('saved',1),('dead',1),('releaseClock',1),('releaseTicksActive',1),
            ('releaseRate',1),('replayTick',2),('linkSaved',2),('levelMeta',55),('linkSkillsP2',14),('gameWork',240)]
    result={name:read(i,name,n).hex() for name,n in fields}
    result['lemmings']=hashlib.sha256(apis[i].memory('SPIRAM',0xfda8,600)).hexdigest()
    if tick%64==0:
        result['terrain']=hashlib.sha256(apis[i].memory('SPIRAM',0xc00,0xfa80-0xc00)).hexdigest()
        result['pixels']=hashlib.sha256(apis[i].memory('SPIRAM',65536,608*200//2)).hexdigest()
    return result

try:
    for i in range(2):
        folder=out/str(i);folder.mkdir(exist_ok=True)
        rom=folder/'MEGALEMM.uze';shutil.copy2(root/'default/MEGALEMM.uze',rom)
        with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
        (folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=3\nResidentBootloader=1\nResidentBootloaderFile=/mnt/c/cuzebox-ex-main/Bootloader.hex\nAudioMasterVolume=0\n')
        log=(folder/'emulator.log').open('w');logs.append(log)
        process=subprocess.Popen([str(a.emulator),str(rom)],cwd=folder,
            env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'},stdout=log,stderr=log)
        processes.append(process)
        for _ in range(100):
            try:api=Api(port,False);break
            except OSError:
                assert process.poll() is None
                time.sleep(.1)
        else:raise RuntimeError('emulator startup failed')
        apis.append(api);api.command('LOAD_ROM WAIT '+str(rom));api.command('STACK_PROBE CLEAR')
        api.frames(300)
        assert read(i,'dataReady')==b'\1',('SD startup failed',i,api.command('STACK_PROBE'))
        probe(i,'ON')
        bits=read(i,'gameBits',2);put(i,sym['gameBits']+1,[(bits[1]&~7)|1])
        api.command(f'BREAK SET {sym["network_tick_done"]//2}')
        if a.preview_check:api.command(f'BREAK SET {sym["network_preview_draw"]//2}')
        for label in ('load_visual_done','load_solid_done','load_steel_done','load_trigger_done'):
            api.command(f'BREAK SET {sym[label]//2}')
        api.command('SET_INPUT 0 256 4')
    for field in range(a.steps*8+700):
        now+=17
        for i,api in enumerate(apis):
            # A 90-field slower peer must not let the other advance through load.
            ls=read(i,'ls',24)
            if i==1 and ls[5]==3 and not slow_until:slow_until=field+90
            if i==1 and slow_until and field<slow_until:continue
            api.frames(1)
            pc=api.command('READ_REGS')['pc']
            if a.preview_check and pc==sym['network_preview_draw']//2:
                confirmed=state(i,0)
                api.command(f'BREAK CLEAR {pc}');api.command(f'BREAK SET {preview_return}');api.frames(1)
                assert api.command('READ_REGS')['pc']==preview_return,'preview did not return to drawing'
                api.command(f'BREAK CLEAR {preview_return}')
                assert state(i,0)==confirmed,('preview changed confirmed state',i)
                preview_seen[i]=True
                print('Confirmed immutable display preview:',i,flush=True)
            label=next((label for label in ('load_visual_done','load_solid_done','load_steel_done','load_trigger_done') if pc==sym[label]//2),None)
            if label:
                v=api.command('STACK_PROBE');v['stage']=label;v['player']=i
                v['gap_bytes']=v['minimum_sp']+1-(sym['_end']&65535)
                load_stacks.append(v)
                print('Load stage:',i,label,v,flush=True)
                api.command('STACK_PROBE CLEAR')
                api.command(f'BREAK CLEAR {pc}');api.command('STEP_INTO');api.wait()
            if pc==sym['network_tick_done']//2:
                tick=int.from_bytes(read(i,'ls',4)[2:4],'little')
                steps[i]+=1;assert tick==steps[i],('duplicate grant',i,tick,steps)
                assert lib.fixture_frame(i)==tick-1,('step without endpoint grant',i,tick,lib.fixture_frame(i))
                current=state(i,tick);seen[i][tick]=current
                if tick in seen[i^1]:
                    other=seen[i^1].pop(tick);seen[i].pop(tick)
                    assert current==other,('simulation desync',tick,{k:(current[k],other[k]) for k in current if current[k]!=other[k]})
                    matched+=1
                    if matched%50==0:print('Matched simulation ticks:',matched,flush=True)
                api.command('BREAK CLEAR ALL');api.command('STEP_INTO');api.wait()
                api.command(f'BREAK SET {sym["network_tick_done"]//2}')
                if a.preview_check and not preview_seen[i]:api.command(f'BREAK SET {sym["network_preview_draw"]//2}')
                if tick==20 and not assignments[i]:
                    put(i,sym['ls']+17,[1,30 if i else 0,3]);assignments[i]=True
                if tick==40:put(i,sym['ls']+17,[2,0,1])
                if tick==60:put(i,sym['ls']+17,[1,31 if i else 1,6 if i else 4])
                if tick==100 and i==1:api.command('SET_INPUT 0 128 20')
            v=probe(i);phase=read(i,'un_uart',42)[34]
            if phase==3 and not ack[i]:probe(i,'ACK 1');ack[i]=field+3
            if ack[i] and field>=ack[i] and not entered[i]:
                probe(i,'ACK 0');probe(i,'RX '+' '.join(map(str,record(0x80,[85,78,4,2,255,1,0,13,12,40]))));entered[i]=True
            ls=read(i,'ls',24)
            assert ls[5]!=7,('network error',i,field,ls.hex(),read(i,'un_uart',42).hex())
        lib.fixture_poll(now)
        for i in range(2):
            data=[]
            while True:
                b=lib.fixture_take(i)
                if b<0:break
                data.append(b)
            if data:
                if i==0 and steps[0]>=30 and not dropped:dropped=True;continue
                probe(i,'RX '+' '.join(map(str,data)))
        if min(steps)>15 and not burst:
            probe(0,'RX '+' '.join(map(str,record(0xb0,[125]*24))));burst=True
        if a.finish:
            if all(read(i,'gameBits')[0]>>5==7 for i in range(2)):break
        elif matched>=a.steps:break
        if field%50==0:
            print('Video fields:',field,'ticks:',steps,'entered:',entered,
                  'link:',[read(i,'ls',24).hex() for i in range(2)],
                  'stack:',[api.command('STACK_PROBE') for api in apis],flush=True)
    assert matched>100 if a.finish else matched>=a.steps,(matched,steps)
    assert dropped and burst and all(assignments),(matched,steps,dropped,burst,assignments)
    if a.finish:assert all(read(i,'gameBits')[0]>>5==7 for i in range(2)),steps
    stacks=[]
    for i,api in enumerate(apis):
        v=api.command('STACK_PROBE');v['gap_bytes']=v['minimum_sp']+1-(sym['_end']&65535)
        stacks.append(v);assert v['gap_bytes']>=16,('stack collision/margin',i,v)
    if a.disconnect:
        lib.fixture_disconnect()
        for _ in range(120):
            now+=17
            for i,api in enumerate(apis):
                api.command('BREAK CLEAR ALL');api.frames(1);probe(i)
            lib.fixture_poll(now)
            for i in range(2):
                data=[]
                while True:
                    b=lib.fixture_take(i)
                    if b<0:break
                    data.append(b)
                if data:probe(i,'RX '+' '.join(map(str,data)))
            if all(read(i,'ls',6)[5]==7 for i in range(2)):break
        assert all(read(i,'ls',6)[5]==7 for i in range(2)),'disconnect not detected'
    for i,api in enumerate(apis):
        api.command('BREAK CLEAR ALL');api.frames(3)
        api.screenshot(out/f'network-player-{i}.png')
    if a.finish or a.disconnect:
        for api in apis:api.command('SET_INPUT 0 8 24')
        for _ in range(300):
            now+=17
            for i,api in enumerate(apis):api.frames(1);probe(i)
            lib.fixture_poll(now)
            for i in range(2):
                data=[]
                while True:
                    b=lib.fixture_take(i)
                    if b<0:break
                    data.append(b)
                if data:probe(i,'RX '+' '.join(map(str,data)))
            if all(read(i,'ls',6)[4]==0 and read(i,'gameBits')[0]>>5==0 for i in range(2)):break
        assert all(read(i,'ls',6)[4]==0 and read(i,'gameBits')[0]>>5==0 for i in range(2)),('session did not close',[(read(i,'ls',24).hex(),read(i,'gameBits',2).hex(),api.command('READ_REGS')) for i,api in enumerate(apis)])
    assert all(v['gap_bytes']>=16 for v in load_stacks),load_stacks
    if a.preview_check:assert all(preview_seen),('preview never exercised',preview_seen)
    report=dict(passed=True,matched_ticks=matched,steps=steps,fields=field,preview_checked=preview_seen,
        dropped_reply_recovered=dropped,escaped_burst=burst,slow_loader_fields=90,
        state_and_terrain_equal=True,stacks=stacks,load_stacks=load_stacks,
        natural_finish=a.finish,disconnect_detected=a.disconnect,session_closed=a.finish or a.disconnect,
        physical_network_tested=False,
        rom_sha256=hashlib.sha256((root/'default/MEGALEMM.uze').read_bytes()).hexdigest())
    (out/a.report).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
finally:
    for api in apis:
        try:api.command('QUIT');api.close()
        except Exception:pass
    for process in processes:
        print('Emulator status:',process.poll(),flush=True)
        try:process.wait(timeout=3)
        except subprocess.TimeoutExpired:process.terminate();process.wait(timeout=3)
    for log in logs:log.close()
    lock.close()
