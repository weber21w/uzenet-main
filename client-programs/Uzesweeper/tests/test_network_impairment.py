#!/usr/bin/env python3
"""Real AVR Uzenet gameplay under packet-level delay, jitter, loss and outages."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import socket
import struct
import sys
import time
from udp_fault_proxy import UdpFaultProxy

ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--emulator',type=Path,required=True)
p.add_argument('--uzenet',type=Path,required=True)
p.add_argument('--support',type=Path,required=True)
p.add_argument('--output',type=Path,required=True)
p.add_argument('--only',choices=('opening','baseline','moderate','poor','severe','blackout'),help='Run one named scenario')
p.add_argument('--actor',type=int,choices=(0,1),default=0,help='Console whose local preview response is measured')
p.add_argument('--small',action='store_true',help='Use Middle instead of Expert')
a=p.parse_args();a.output.mkdir(parents=True,exist_ok=True)
sys.path.insert(0,str(a.support.resolve()))
from uzenet_local import LocalNetwork
from test_uzenet_room import port
from cuzebox_api import CUzeBoxApi
assert 'UV3_HEADER_SIZE' in (a.uzenet/'custom-firmware/include/un_relay.h').read_text(), 'Use a current UV3 Room server with the current emulator'
symbols={v[-1]:int(v[0],16)&65535 for line in subprocess.check_output(['avr-nm','-n',str(ROOT/'default/uzesweeper.elf')],text=True).splitlines() if len(v:=line.split())==3}
import re
symbols.update({re.sub(r'\.lto_priv\.\d+$','',k):v for k,v in list(symbols.items())})
network=LocalNetwork(a.uzenet,a.output/'services')
virtual_fields=0
clock_file=(a.output/'room-clock.us').resolve();clock_file.write_bytes(bytes(8))
clock_fd=os.open(clock_file,os.O_RDWR)
proxy=UdpFaultProxy(clock=lambda:virtual_fields/60)
processes=[];apis=[];logs=[]
report={'passed':False,'rom_sha256':hashlib.sha256((ROOT/'default/uzesweeper.uze').read_bytes()).hexdigest(),
        'emulator_sha256':hashlib.sha256(a.emulator.read_bytes()).hexdigest(),'scenarios':[],
        'scope':'Real AVR ROMs and authenticated TLS/UDP. Gameplay packet delay, jitter, loss and private Room monotonic deadlines share AVR video time; debugger pauses do not expire the server. TCP bootstrap, certificate time and UART are unchanged.'}

def command(api,text):
    value=api.command(text);assert value.get('ok'),(text,value);return value

def mem(i,name,n=1,offset=0):
    data=bytearray()
    while len(data)<n:
        length=min(256,n-len(data))
        part=command(apis[i],f'READ_MEM SRAM {symbols[name]+offset+len(data)} {length}')['values']
        assert len(part)==length,('Short debugger read',name,length,len(part))
        data.extend(part)
    return bytes(data)

def advance(frames=1,buttons=(0,0)):
    global virtual_fields
    # All UDP deadlines, the private Room lease/challenge clock, and AVR
    # video/network clocks advance together. Debugger I/O cannot expire a
    # server challenge while freezing the two guest processors.
    remaining=frames
    while remaining:
        step=min(2,remaining);remaining-=step
        virtual_fields+=step
        os.pwrite(clock_fd,struct.pack('<Q',round(virtual_fields*1000000/60)),0)
        for i,api in enumerate(apis):
            command(api,f'PACKET_INPUT 0 {buttons[i]} 16');command(api,f'RUN_FRAMES {step}')
        for api in apis:api.wait_run_complete(20)
        proxy.snapshot()

def press(buttons,frames=3):advance(frames,buttons);advance(3)

def cell(data,x,y):
    value=data[(x//2)*20+y];return value&15 if x&1 else value>>4

def state(i):
    return (mem(i,'field',300),mem(i,'viewfield',300),mem(i,'safeRemaining',2),mem(i,'numflags'),
            bytes([mem(i,'flags')[0]&0x57]),mem(i,'boardRandom',4),mem(i,'boardAffectedMask'))

def pending(i):
    data=mem(i,'net',98)
    action=(int.from_bytes(data[91:93],'little')>>10)&7
    return data[85]!=0 or int.from_bytes(mem(i,'coop',2,46),'little')!=0 or data[95] or data[96]

def healthy():
    for i in range(2):
        data=mem(i,'net',98)
        assert mem(i,'onlineActive')[0] and data[87] and not data[89],('Network session failed',i,list(data),proxy.snapshot())

def settled(predicate=lambda:True,timeout=25):
    start=time.monotonic();start_field=virtual_fields
    # The budget uses the same clock as packet delivery and the Room lease.
    # Debugger queries can take much longer than the video time they observe.
    while virtual_fields-start_field<timeout*60 and time.monotonic()-start<180:
        healthy()
        if not any(pending(i) for i in range(2)) and predicate() and state(0)==state(1):
            report.setdefault('settle_observations',[]).append({
                'video_fields':virtual_fields-start_field,
                'wall_ms':round((time.monotonic()-start)*1000,1)})
            return round((time.monotonic()-start)*1000,1)
        advance(2)
    raise AssertionError(('Boards did not converge',virtual_fields-start_field,state(0)[2:],state(1)[2:],list(mem(0,'net',102)),list(mem(1,'net',102)),proxy.snapshot()))

def move_to(i,target):
    for _ in range(50):
        x,y=mem(i,'players',2,2)
        if (x,y)==target:return
        tx,ty=target;buttons=[0,0]
        buttons[i]=(128 if x<tx else 64 if x>tx else 0)|(32 if y<ty else 16 if y>ty else 0)
        press(tuple(buttons),3)
    raise AssertionError(('Physical cursor did not reach target',i,target,list(mem(i,'players',6)),list(mem(i,'flags'))))

def tile(i,x,y):
    scale=1 if mem(i,'flags')[0]&64 else 2
    tx=1+(x+mem(i,'xoff')[0])*scale;ty=7+(y+mem(i,'yoff')[0])*scale
    offset=ty*32+tx;value=mem(i,'vram',1,offset)[0]
    if value<9:
        saved=mem(i,'ram_tiles_restore',3,value*3)
        assert int.from_bytes(saved[:2],'little')==symbols['vram']+offset
        value=saved[2]
    return value

def expected_tile(i,value):return 39+(60+value if mem(i,'flags')[0]&64 else value*4)

def find_cell(i=0,safe=False,exclude=()):
    view=mem(i,'viewfield',300);mines=mem(i,'field',300);x,y=mem(i,'players',2,2)
    choices=[(cx,cy) for cx in range(w) for cy in range(h)
             if (cx,cy) not in exclude and cell(view,cx,cy)==0 and (not safe or 2<=cell(mines,cx,cy)<=9)]
    assert choices,'No suitable covered cell'
    return min(choices,key=lambda c:abs(c[0]-x)+abs(c[1]-y))

def local_action(i,target,button,visible,label,wait_before=True):
    move_to(i,target)
    if wait_before:settled()
    before=state(i)
    if button==256:
        buttons=[0,0];buttons[i]=button;advance(2,tuple(buttons));buttons[i]=0
    else:buttons=[0,0];buttons[i]=button
    seen=None;unconfirmed=None
    for frames in range(1,5):
        advance(1,tuple(buttons))
        if tile(i,*target)==expected_tile(i,visible):
            seen=frames;after=state(i)
            # Before STARTED there is no agreed minefield: the first preview
            # temporarily uses field/boardRandom to generate its candidate.
            # Agreed cells, counters, outcome and contribution mask stay fixed.
            if before[4][0]&4:
                unconfirmed=after==before
            else:
                unconfirmed=after[1:5]+after[6:]==before[1:5]+before[6:]
            break
    advance(3) # Ensure the debugger lets a full released input poll execute.
    assert seen is not None,(label,'Local feedback waited for network',target,proxy.snapshot())
    return {'action':label,'console':i,'cell':list(target),'local_video_fields':seen,'canonical_unchanged_at_feedback':unconfirmed}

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
        folder=a.output/f'player-{i+1}';folder.mkdir()
        cfg=network.identities[i]['config']
        with cfg.open('a') as f:
            f.write('ResidentBootloader=0\nFrameRateLimiter=0\nAudioMasterVolume=0\nSerialRoute="7"\nEspAtUzenetLinkEnabled="1"\nEspAtTranslinkEnabled="0"\n')
            f.write(f'EspAtUzenetLinkKind="1"\nEspAtUzenetLinkHost="localhost"\nEspAtUzenetLinkPort="{network.room_port}"\nEspAtUzenetLinkAuth="3"\nEspAtUzenetLinkPki="{i}"\nEspAtUzenetLinkCa="{i}"\n')
        log=(folder/'emulator.log').open('w');logs.append(log);api_port=port()
        processes.append(subprocess.Popen([str(a.emulator.resolve()),'--headless','--paused','--config',str(cfg),'--api-port',str(api_port),str(ROOT/'default/uzesweeper.uze')],cwd=folder,stdout=log,stderr=log,
            env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy',LD_PRELOAD=str(shim.resolve()),UZSW_TEST_UDP_PROXY=str(proxy.port))))
        api=CUzeBoxApi(port=api_port,timeout=15);api.wait_ready(20);api.sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);apis.append(api)
        for slot in (0,1):command(api,f'PACKET_INPUT {slot} 0 16')
    advance(320)
    if not a.small:press((128,128)) # MIDDLE -> EXPERT
    press((32,32));press((256,256)) # Title -> UZENET ONLINE
    for _ in range(400):
        advance(2)
        if all(mem(i,'net',1,87)[0] for i in range(2)):break
    else:raise AssertionError(('Match did not start through UDP proxy',proxy.snapshot()))
    w,h=mem(0,'fwidth')[0],mem(0,'fheight')[0]
    report['board']=[w,h];report['local_console']=a.actor;report['assigned_seats']=[mem(i,'net',1,83)[0] for i in range(2)];print('Joined through real UDP proxy',report['board'],flush=True)
    advance(6) # Release the join control and consume the game's input guard.
    if a.only=='opening':
        # Exercise mine generation and the initial flood under impaired UDP,
        # in addition to the numbered-cell reveals in the profile matrix.
        proxy.configure('opening',300,100,.30,9921)
        root=tuple(mem(a.actor,'players',2,2))
        record={'name':'opening','one_way_latency_ms':300,'jitter_ms':100,
                'loss_probability':.30,'actions':[]};report['scenarios'].append(record)
        record['actions'].append(local_action(a.actor,root,256,1,'first_reveal'))
        assert record['actions'][0]['canonical_unchanged_at_feedback'],record
        before=mem(a.actor,'players',2);buttons=[0,0];buttons[a.actor]=128
        advance(3,tuple(buttons));advance(3)
        after=mem(a.actor,'players',2)
        assert after!=before,('Local cursor stopped during opening',before,after)
        record['local_movement']={'before':list(before),'after':list(after),'video_fields':3}
        record['settle_ms']=settled(lambda:bool(mem(0,'flags')[0]&4)
                                  and cell(mem(0,'viewfield',300),*root)==1)
        view=mem(0,'viewfield',300)
        record['revealed_cells']=sum(1 for x in range(w) for y in range(h) if 1<=cell(view,x,y)<=9)
        assert record['revealed_cells']>=9,record
        advance(30);settled()
        record['network']=proxy.snapshot()
        assert record['network']['counters'].get('random_drops',0)>0,record
        record['canonical_sha256']=hashlib.sha256(b''.join(state(0))).hexdigest()
        record['passed']=True
    else:
        press((256,0));settled(lambda:bool(mem(0,'flags')[0]&4))
    profiles=[('baseline',0,0,0),('moderate',80,20,.05),('poor',150,50,.15),('severe',300,100,.30)]
    for index,(name,latency,jitter,loss) in enumerate(profiles):
        if a.only and a.only!=name:continue
        proxy.configure(name,latency,jitter,loss,7341+index)
        record={'name':name,'one_way_latency_ms':latency,'jitter_ms':jitter,'loss_probability':loss,'actions':[]}
        report['scenarios'].append(record)
        print('Testing',name,flush=True);advance(20);settled()
        target=find_cell(a.actor);move_to(a.actor,target)
        for visible,label in [(13,'flag'),(14,'question'),(0,'unmark')]:
            record['actions'].append(local_action(a.actor,target,1,visible,label))
            delay=settled(lambda:cell(mem(0,'viewfield',300),*target)==visible)
            record['actions'][-1]['settle_ms']=delay
        safe=find_cell(a.actor,safe=True)
        value=cell(mem(a.actor,'field',300),*safe)
        record['actions'].append(local_action(a.actor,safe,256,value,'reveal'))
        record['actions'][-1]['settle_ms']=settled(lambda:cell(mem(0,'viewfield',300),*safe)==value)
        target=find_cell(a.actor);move_to(0,target);move_to(1,target);settled()
        advance(3,(1,1));advance(3)
        record['conflicting_flags_settle_ms']=settled(lambda:cell(mem(0,'viewfield',300),*target)==13)
        # Stable equality is checked only after all scripted actions are
        # acknowledged; equal old boards are not a convergence success.
        advance(30);settled(lambda:cell(mem(0,'viewfield',300),*target)==13)
        if loss:
            assert all(v['canonical_unchanged_at_feedback'] for v in record['actions']),record
        record['network']=proxy.snapshot()
        if loss:
            assert record['network']['counters'].get('random_drops',0)>0,record
            assert record['network']['observed_delivery_delay_ms']['min']>=latency-jitter-.5,record
            data_drops=sum(n for key,n in record['network']['packet_types'].items()
                           if ':drop:' in key and int(key.rsplit(':',1)[1]) in (3,4,8,66,132,16,17,18,19,20,21))
            assert data_drops>0,('No real gameplay/recovery datagrams were lost',record)
            record['dropped_gameplay_or_fetch_packets']=data_drops
        assert record['network']['counters'].get('direct_tx',0)+record['network']['counters'].get('relay_tx',0)>0
        record['canonical_sha256']=hashlib.sha256(b''.join(state(0))).hexdigest()
        record['passed']=True
        print('PASS',name,'local fields',[v['local_video_fields'] for v in record['actions']], 'dropped',record['network']['counters'].get('dropped',0),flush=True)
    # A bounded complete outage builds a real local action backlog. New flags
    # must remain visible while no UDP path can deliver a grant.
    if not a.only or a.only=='blackout':
        proxy.configure('blackout',150,50,.15,8417);settled()
        target=find_cell(a.actor,safe=True);value=cell(mem(a.actor,'field',300),*target)
        move_to(a.actor,target);settled();flags_before=mem(0,'numflags')[0]
        # Keep the outage active while driving the burst and then advance both
        # actual AVR clocks by >=2.5 seconds. Debugger query time must not shorten
        # the outage or consume its budget before the final click is captured.
        blackout_start=time.monotonic();blackout_field=virtual_fields;proxy.blackout(60)
        record={'name':'blackout','minimum_video_fields':150,'actions':[]};report['scenarios'].append(record)
        peak_queue=0
        for visible,label in [(13,'flag'),(14,'question'),(0,'unmark')]:
            record['actions'].append(local_action(a.actor,target,1,visible,label+'_during_blackout',False))
            peak_queue=max(peak_queue,mem(a.actor,'net',1,85)[0])
        record['actions'].append(local_action(a.actor,target,256,value,'reveal_during_blackout',False))
        peak_queue=max(peak_queue,mem(a.actor,'net',1,85)[0]);assert peak_queue>=2,('No real local action backlog',record)
        record['peak_queued_actions']=peak_queue
        assert any(v['canonical_unchanged_at_feedback'] for v in record['actions'])
        advance(150);proxy.blackout(0)
        record['outage_video_fields']=virtual_fields-blackout_field
        record['wall_duration_ms']=round((time.monotonic()-blackout_start)*1000,1)
        record['settle_ms']=settled(lambda:cell(mem(0,'viewfield',300),*target)==value
                                    and mem(0,'numflags')[0]==flags_before)
        record['network']=proxy.snapshot();assert record['network']['counters'].get('blackout_drops',0)>0
        record['rebind_recoveries']=[mem(i,'net',1,101)[0] for i in range(2)]
        assert max(record['rebind_recoveries'])>0,'Outage did not exercise the transient NOT_READY path'
        record['passed']=True
    report['passed']=True;print('PASS all packet impairment scenarios',flush=True)
finally:
    try:report['final_proxy']=proxy.snapshot()
    except RuntimeError as exc:report['proxy_error']=str(exc)
    (a.output/'results.json').write_text(json.dumps(report,indent=2)+'\n')
    for api in apis:api.close()
    for process in processes:
        if process.poll() is None:process.terminate()
        process.wait(timeout=10)
    for log in logs:log.close()
    network.stop();proxy.close();os.close(clock_fd)
