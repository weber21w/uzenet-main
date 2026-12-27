#!/usr/bin/env python3
"""Two real AVR games, private authenticated loopback Room, physical pad input."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import socket
import struct
import subprocess
import sys
import time

ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--emulator',type=Path,required=True)
p.add_argument('--uzenet',type=Path,required=True)
p.add_argument('--support',type=Path,required=True,help='CUzeBox tools directory containing uzenet_local.py')
p.add_argument('--expert',action='store_true',help='Exercise the 30x20 board')
p.add_argument('--output',type=Path,default=ROOT/'build/network-test')
a=p.parse_args()
sys.path.insert(0,str(a.support.resolve()))
from uzenet_local import LocalNetwork
from test_uzenet_room import port
from cuzebox_api import CUzeBoxApi
assert 'UV3_HEADER_SIZE' in (a.uzenet/'custom-firmware/include/un_relay.h').read_text(), 'Use a current UV3 Room server with the current emulator'
symbols={v[-1]:int(v[0],16)&65535 for line in subprocess.check_output(['avr-nm','-n',str(ROOT/'default/uzesweeper.elf')],text=True).splitlines() if len(v:=line.split())==3}
import re
symbols.update({re.sub(r'\.lto_priv\.\d+$','',k):v for k,v in list(symbols.items())})
a.output.mkdir(parents=True,exist_ok=True)
network=LocalNetwork(a.uzenet,a.output/'services')
virtual_fields=0
clock_file=(a.output/'room-clock.us').resolve();clock_file.write_bytes(bytes(8))
clock_fd=os.open(clock_file,os.O_RDWR)
def tick(frames):
    global virtual_fields
    virtual_fields+=frames
    os.pwrite(clock_fd,struct.pack('<Q',round(virtual_fields*1000000/60)),0)
processes=[];apis=[];logs=[];stack_ranges=[]
report={'passed':False,'rom_sha256':hashlib.sha256((ROOT/'default/uzesweeper.uze').read_bytes()).hexdigest()}
def command(api,text):
    result=api.command(text)
    assert result.get('ok'),(text,result)
    return result

def mem(api,name,n=1,offset=0):
    data=bytearray()
    while len(data)<n:
        length=min(256,n-len(data))
        part=command(api,f'READ_MEM SRAM {symbols[name]+offset+len(data)} {length}')['values']
        assert len(part)==length,('Short debugger read',name,length,len(part))
        data.extend(part)
    return bytes(data)

def batch(frames=10,buttons=(0,0)):
    tick(frames)
    for i,api in enumerate(apis):
        command(api,f'PACKET_INPUT 0 {buttons[i]} 16')
        command(api,f'RUN_FRAMES {frames}')
    for api in apis:api.wait_run_complete(20)

def press(buttons,frames=3):
    batch(frames,buttons);batch(3)

def settle():
    for _ in range(500):
        batch(10)
        if all(not mem(api,'net',1,85)[0] and not int.from_bytes(mem(api,'coop',2,46),'little') for api in apis) and mem(apis[0],'viewfield',300)==mem(apis[1],'viewfield',300):
            return
    raise AssertionError(('Journal did not drain',debug()))

def menu_choice(index,row):
    buttons=[0,0];buttons[index]=8;press(tuple(buttons));batch(6)
    assert mem(apis[index],'menuOpen')[0],('Menu did not open',index,list(mem(apis[index],'flags')),list(mem(apis[index],'onlineActive')),list(mem(apis[index],'pce_mix_mode')),list(mem(apis[index],'players',19)))
    for _ in range(row):
        buttons[index]=32;press(tuple(buttons))
    buttons[index]=256;press(tuple(buttons));batch(10)

def cell(data,x,y):
    v=data[(x//2)*20+y]
    return v&15 if x&1 else v>>4

def move_to(index,x,y):
    for _ in range(50):
        gx,gy=mem(apis[index],'players',2,2)
        if (gx,gy)==(x,y):return
        buttons=[0,0]
        buttons[index]=(128 if gx<x else 64 if gx>x else 0)|(32 if gy<y else 16 if gy>y else 0)
        press(tuple(buttons))
    raise AssertionError('Could not move physical cursor')

def mark_stacks():
    for api in apis:
        low=symbols['__bss_end'];high=command(api,'READ_REGS')['sp']-64
        assert high-low>=100,('Insufficient stack margin before preview test',low,high)
        at=low
        while at<high:
            n=min(64,high-at,4096-(at&4095))
            command(api,f'WRITE_MEM SRAM {at&4095} '+' '.join(['165']*n));at+=n
        stack_ranges.append((low,high))

def stack_margins():
    margins=[]
    for api,(low,high) in zip(apis,stack_ranges):
        data=bytearray();at=low
        while at<high:
            n=min(64,high-at,4096-(at&4095))
            data.extend(command(api,f'READ_MEM SRAM {at&4095} {n}')['values']);at+=n
        first=next((i for i,b in enumerate(data) if b!=165),len(data))
        assert first>=32,('Stack reached the static-data guard',first)
        margins.append(first)
    return margins

def solo(index,frames,buttons=0):
    api=apis[index];command(api,f'PACKET_INPUT 0 {buttons} 16')
    while frames:
        step=min(10,frames);frames-=step;tick(step)
        command(api,f'RUN_FRAMES {step}');api.wait_run_complete(20)

def drawn(api,x,y):
    big=bool(mem(api,'flags')[0]&64);scale=1 if big else 2
    tx=1+(x+mem(api,'xoff')[0])*scale;ty=7+(y+mem(api,'yoff')[0])*scale
    offset=ty*32+tx
    value=mem(api,'vram',1,offset)[0]
    if value<9:
        saved=mem(api,'ram_tiles_restore',3,value*3)
        assert int.from_bytes(saved[:2],'little')==symbols['vram']+offset
        value=saved[2]
    return value

def expected_tile(api,value):
    return 9+30+(60+value if mem(api,'flags')[0]&64 else value*4)

def screenshot(api,path):
    info=command(api,'SCREENSHOT_CAPTURE');data=bytearray()
    while len(data)<info['size']:
        data.extend(command(api,f'SCREENSHOT_READ {len(data)} 4096')['values'])
    path.write_bytes(data);command(api,'SCREENSHOT_CLEAR')

def debug():
    return [{'online':list(mem(api,'onlineActive')),'net':list(mem(api,'net',89)),
             'flags':list(mem(api,'flags')),'serial':command(api,'SERIAL_STATUS')} for api in apis]
try:
    shim=a.output/'udp_fault_shim.so'
    subprocess.run(['cc','-shared','-fPIC','-O2','-Wall','-Wextra','-Werror',str(ROOT/'tests/udp_fault_shim.c'),'-ldl','-o',str(shim)],check=True)
    saved={name:os.environ.get(name) for name in ('LD_PRELOAD','UZSW_TEST_ROOM_CLOCK')}
    os.environ['LD_PRELOAD']=str(shim.resolve());os.environ['UZSW_TEST_ROOM_CLOCK']=str(clock_file)
    try:network.start()
    finally:
        for name,value in saved.items():
            if value is None:os.environ.pop(name,None)
            else:os.environ[name]=value
    for i in range(2):
        folder=a.output/f'player-{i+1}';folder.mkdir(exist_ok=True)
        cfg=network.identities[i]['config']
        with cfg.open('a') as f:f.write('ResidentBootloader=0\nFrameRateLimiter=0\nAudioMasterVolume=0\nSerialRoute="7"\nEspAtUzenetLinkEnabled="1"\nEspAtTranslinkEnabled="0"\n')
        # Current UzeNet firmware has a dedicated saved TLS link profile;
        # the legacy SAVETRANSLINK fields are not its endpoint configuration.
        with cfg.open('a') as f:
            f.write(f'EspAtUzenetLinkKind="1"\nEspAtUzenetLinkHost="localhost"\nEspAtUzenetLinkPort="{network.room_port}"\nEspAtUzenetLinkAuth="3"\nEspAtUzenetLinkPki="{i}"\nEspAtUzenetLinkCa="{i}"\n')
        apiPort=port();log=(folder/'emulator.log').open('w');logs.append(log)
        processes.append(subprocess.Popen([str(a.emulator.resolve()),'--headless','--paused','--config',str(cfg),'--api-port',str(apiPort),str(ROOT/'default/uzesweeper.uze')],cwd=folder,stdout=log,stderr=log,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy')))
        api=CUzeBoxApi(port=apiPort,timeout=15);api.wait_ready(20);api.sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);apis.append(api)
        for slot in (0,1):command(api,f'PACKET_INPUT {slot} 0 16')
    batch(320)
    if a.expert:press((128,128)) # Right: MIDDLE -> EXPERT
    press((32,32));press((256,256)) # Title -> UZENET ONLINE
    for api in apis:
        command(api,'SERIAL_TRACE CLEAR');command(api,'SERIAL_TRACE ON')
    print('Connecting two AVR games...',flush=True)
    for j in range(100):
        batch(10)
        # ABI: UnMinimal 42, UnPad 3, request6, queue16, cursor4, seed4,
        # lastVsync2, since2, elapsed2, lastTime2, seat/read/count/guard4, bools4.
        if all(mem(api,'net',1,87)[0] for api in apis):break
        if j%50==49:
            print('Join status',debug(),flush=True)
            print('ESP STATUS',[command(api,'ESP_STATUS') for api in apis],flush=True)
            for i,api in enumerate(apis):
                (a.output/f'join-trace-{i}.json').write_text(json.dumps(command(api,'SERIAL_TRACE READ 0 4096')))
    else:raise AssertionError(('Match did not start',debug()))
    report['joined']=True
    print('Joined; checking board and input...',flush=True)
    batch(30)
    assert mem(apis[0],'fwidth')==mem(apis[1],'fwidth')
    mark_stacks()
    # First reveals draw locally while the peer cannot provide a new grant.
    # Use different opening coordinates to exercise provisional generation.
    w,h=mem(apis[0],'fwidth')[0],mem(apis[0],'fheight')[0]
    move_to(1,min(w-1,w//2+1),min(h-1,h//2+1))
    solo(0,30)
    root=tuple(mem(apis[0],'players',2,2))
    solo(0,3,256);solo(0,2)
    assert not mem(apis[0],'flags')[0]&4,'Unagreed first reveal changed canonical flags'
    assert not any(mem(apis[0],'viewfield',300)),'Unagreed first reveal changed canonical cells'
    assert drawn(apis[0],*root)==expected_tile(apis[0],1),'First reveal was not drawn while peer paused'
    report['instant_first_reveal']={'cell':list(root),'frames_after_release':2}
    work=0
    while mem(apis[0],'net',1,95)[0]:
        solo(0,1);work+=1
        assert work<90,'Provisional flood stopped making progress'
    report['first_preview_work_frames']=work
    assert not mem(apis[0],'flags')[0]&4
    solo(0,2) # Present the completed preview in a fully rendered video frame.
    screenshot(apis[0],a.output/'first-reveal-pending.png')
    solo(1,3,256);solo(1,3)
    batch(100)
    assert all(mem(api,'flags')[0]&4 for api in apis),debug()
    assert mem(apis[0],'field',300)==mem(apis[1],'field',300),'Minefield mismatch'
    assert mem(apis[0],'viewfield',300)==mem(apis[1],'viewfield',300),'Reveal mismatch'
    report['first_reveal_remaining']=int.from_bytes(mem(apis[0],'safeRemaining',2),'little')
    screenshot(apis[0],a.output/'online-board.png')
    # The remote console marks a genuinely covered cell, including mark cycling.
    view=mem(apis[0],'viewfield',300)
    w,h=mem(apis[0],'fwidth')[0],mem(apis[0],'fheight')[0]
    target=next((x,y) for x in range(w) for y in range(h) if cell(view,x,y)==0)
    move_to(1,*target);move_to(0,*target)
    press((1,1));settle()
    assert cell(mem(apis[0],'viewfield',300),*target)==13
    assert mem(apis[0],'viewfield',300)==mem(apis[1],'viewfield',300)
    report['conflicting_flag_reconciliation']=True
    press((0,1));settle() # FLAG -> QUESTION after identical flag intents.
    press((0,1));settle()
    press((0,1));settle()
    assert mem(apis[0],'numflags')==mem(apis[1],'numflags')==bytes([1])
    assert mem(apis[0],'viewfield',300)==mem(apis[1],'viewfield',300),'Mark mismatch'
    report['remote_mark']=True
    press((0,1));settle()
    assert cell(mem(apis[0],'viewfield',300),*target)==14
    press((0,1));settle()
    assert cell(mem(apis[0],'viewfield',300),*target)==0
    # Pause one console until its peer has exhausted all available grants.
    move_to(0,*target)
    command(apis[0],'RUN_FRAMES 30');apis[0].wait_run_complete(20)
    assert mem(apis[0],'net',1,42)[0]==3,'Expected deferred network wait'
    # Queue a mark while the peer cannot grant it, then move away. Its
    # eventual target must be the click's cell, not the later pointer cell.
    for mask in (1,0):
        command(apis[0],f'PACKET_INPUT 0 {mask} 16');command(apis[0],'RUN_FRAMES 3');apis[0].wait_run_complete(20)
    assert cell(mem(apis[0],'viewfield',300),*target)==0,'Unagreed mark changed canonical cells'
    assert drawn(apis[0],*target)==expected_tile(apis[0],13),'Flag preview did not draw while peer paused'
    report['instant_flag']=True
    before=mem(apis[0],'players',2)
    direction=128 if target[0]+1<w else 64
    command(apis[0],f'PACKET_INPUT 0 {direction} 16')
    command(apis[0],'RUN_FRAMES 3');apis[0].wait_run_complete(20)
    after=mem(apis[0],'players',2)
    assert before!=after,('Local pointer stalled',before,after)
    assert mem(apis[0],'viewfield',300)==mem(apis[1],'viewfield',300)
    report['local_movement_while_peer_paused']={'before':list(before),'after':list(after),'frames':3}
    batch(80)
    assert cell(mem(apis[0],'viewfield',300),*target)==13,'Queued mark lost or redirected'
    assert mem(apis[0],'viewfield',300)==mem(apis[1],'viewfield',300)
    report['queued_click_coordinates']=list(target)
    view=mem(apis[0],'viewfield',300);mines=mem(apis[0],'field',300)
    safe=next((x,y) for x in range(w) for y in range(h) if cell(view,x,y)==0 and cell(mines,x,y)!=10)
    move_to(0,*safe);solo(0,30)
    remaining=mem(apis[0],'safeRemaining',2)
    solo(0,3,256);solo(0,3)
    assert cell(mem(apis[0],'viewfield',300),*safe)==0 and mem(apis[0],'safeRemaining',2)==remaining
    assert drawn(apis[0],*safe)==expected_tile(apis[0],cell(mines,*safe)),'Reveal preview did not draw while peer paused'
    report['instant_reveal']=list(safe)
    batch(100)
    assert mem(apis[0],'viewfield',300)==mem(apis[1],'viewfield',300)
    assert mem(apis[0],'safeRemaining',2)==mem(apis[1],'safeRemaining',2)
    old=mem(apis[0],'field',300)
    menu_choice(0,1);settle()
    assert mem(apis[0],'flags')[0]&4 and int.from_bytes(mem(apis[0],'coop',2,20),'little')&3,'First reset vote reset the active field'
    menu_choice(1,1);settle()
    assert not any(mem(api,'flags')[0]&4 for api in apis),'Restart failed'
    assert all(int.from_bytes(mem(api,'safeRemaining',2),'little')==w*h-mem(api,'nummines')[0] for api in apis)
    press((0,256));batch(100)
    assert mem(apis[0],'field',300)==mem(apis[1],'field',300)
    assert mem(apis[0],'viewfield',300)==mem(apis[1],'viewfield',300)
    assert mem(apis[0],'field',300)!=old,'Restart reused seed'
    report['restart']=True
    # Graceful synchronized SELECT -> local game on both.
    for api in apis:command(api,"SERIAL_TRACE ON")
    menu_choice(0,2)
    for _ in range(120):
        batch(10)
        if all(not mem(api,'onlineActive')[0] for api in apis):break
    assert all(not mem(api,'onlineActive')[0] for api in apis),debug()
    report['leave']=True
    report['cancel_fence']=[mem(api,'um_session_reusable')[0] for api in apis]
    for i,api in enumerate(apis):
        (a.output/f'leave-trace-{i}.json').write_text(json.dumps(command(api,'SERIAL_TRACE READ 0 2048')))
    # A transport fault may require the bounded GPIO0-safe reset fallback.
    # Both paths must subsequently admit a real new game.
    # onlineActive clears before the copro VM/audio probe finishes. Wait for
    # that real hardware transition before sending the next menu button.
    for _ in range(120):
        batch(8)
        if all(mem(api,'pce_mix_mode')[0]&1 for api in apis):break
    batch(8)
    menu_choice(0,2);menu_choice(1,2)
    for _ in range(500):
        batch(10)
        if all(mem(api,'net',1,87)[0] for api in apis):break
    else:raise AssertionError(('Rejoin failed',debug()))
    report['rejoin']=True
    report['stack_untouched_canary_bytes']=stack_margins()
    # Drop one console with an unconfirmed mark. The survivor must retain
    # the journal and local presentation through automatic recovery.
    view=mem(apis[0],'viewfield',300)
    target=next((x,y) for x in range(w) for y in range(h) if cell(view,x,y)==0)
    move_to(0,*target);batch(40)
    confirmed=mem(apis[0],'field',300)
    solo(0,30);solo(0,3,1);solo(0,3)
    assert mem(apis[0],'preview',1,104)[0],'Expected pending preview before disconnect'
    processes[1].terminate();processes[1].wait(timeout=10)
    solo(0,1400)
    assert mem(apis[0],'onlineActive')[0] and mem(apis[0],'coop',1,55)[0],'Automatic recovery did not start'
    assert drawn(apis[0],*target)==expected_tile(apis[0],13),'Reconnect dropped the local flag preview'
    assert mem(apis[0],'field',300)==confirmed
    apis[1].close()
    folder=a.output/'player-2';cfg=network.identities[1]['config'];apiPort=port()
    log=(folder/'restarted.log').open('w');logs.append(log)
    processes[1]=subprocess.Popen([str(a.emulator.resolve()),'--headless','--paused','--config',str(cfg),'--api-port',str(apiPort),str(ROOT/'default/uzesweeper.uze')],cwd=folder,stdout=log,stderr=log,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'))
    apis[1]=CUzeBoxApi(port=apiPort,timeout=15);apis[1].wait_ready(20);apis[1].sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
    for slot in (0,1):command(apis[1],f'PACKET_INPUT {slot} 0 16')
    solo(1,320);solo(1,3,32);solo(1,3);solo(1,3,256);solo(1,3)
    for _ in range(250):
        batch(10)
        if all(mem(api,'net',1,87)[0] for api in apis) and not mem(apis[0],'coop',1,55)[0]:break
    else:raise AssertionError(('Automatic recovery did not rejoin',debug()))
    batch(100)
    assert mem(apis[0],'field',300)==mem(apis[1],'field',300)==confirmed
    assert mem(apis[0],'viewfield',300)==mem(apis[1],'viewfield',300)
    assert cell(mem(apis[0],'viewfield',300),*target)==13,'Pending flag was not replayed'
    assert not int.from_bytes(mem(apis[0],'coop',2,46),'little'),'Acknowledged flag remained pending'
    report['disconnect_recovery']={'pending_flag_replayed':True,'cell':list(target)}
    report['passed']=True
    print('PASS',report,flush=True)
finally:
    (a.output/'results.json').write_text(json.dumps(report,indent=2)+'\n')
    for api in apis:api.close()
    for process in processes:
        process.terminate();process.wait(timeout=10)
    for log in logs:log.close()
    network.stop()
    os.close(clock_fd)
