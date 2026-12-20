# Legacy whole-world rollback fixture for builds through 8; current tests use check_authority_network.py.
"""Paired real AVR ROMs and real firmware endpoints, with timed UART/PA7.
The peer link is modeled locally, not public matchmaking or physical Wi-Fi.
"""
import ctypes as C,json,shutil,struct
from avr_test_utils import *
F=R.parents[1]/'custom-firmware';D=R/'build/network-test';D.mkdir(exist_ok=True)
subprocess.run(['cc','-std=c99','-O2','-Wall','-Wextra','-fPIC','-shared','-I'+str(F/'include'),
    *[str(F/'src'/('un_'+n+'.c')) for n in ('wire','endpoint','services','game','client','direct','relay','pace','oob')],
    str(F/'tests/relay_crypto.c'),str(R/'tests/network_peer_fixture.c'),'-lcrypto','-o',str(D/'peer.so')],check=True)
lib=C.CDLL(str(D/'peer.so'));lib.fixture_reset()
sym=symbols(R/'build/ZOMBNET.elf')
size=int(next(x.split()[1] for x in subprocess.check_output(['avr-nm','-S',str(R/'build/ZOMBNET.elf')],text=True).splitlines() if x.split()[-1]=='world'),16)
def record(kind,payload):
    data=bytes([kind])+bytes(payload);crc=0
    for b in data:
        crc^=b
        for _ in range(8):crc=((crc<<1)^(7 if crc&128 else 0))&255
    return bytes([126])+b''.join(bytes([125,b^32]) if b in (125,126) else bytes([b]) for b in data+bytes([crc]))+bytes([126])
apis=[];processes=[];logs=[];now=0;ack=[0,0];entered=[False,False];dropped=False
seen=[{},{}];compared=set();fetched=[0,0];latest=[0,0];max_depth=0;started_field=None
def read(i,name,n):return apis[i].memory('SRAM',sym[name],n)
def net(i):
    v=read(i,'znet',16)
    return dict(zip(('frame','replay_end','rollbacks','replayed','phase','error','seat','op'),struct.unpack('<IIHHBBBB',v)))
def probe(i,extra=''):
    p=apis[i].command('NET_PROBE '+extra)
    assert not p['overrun'],(i,p,net(i),read(i,'un_uart',46).hex(),read(i,'znet_window',1).hex())
    for b in p['tx']:lib.fixture_byte(i,b,now)
    return p
try:
    for i in range(2):
        folder=D/str(i);folder.mkdir(exist_ok=True);rom=folder/'ZOMBNET.UZE';shutil.copy2(R/'default/ZOMBNET.UZE',rom)
        a,p,log=launch(folder,rom);apis.append(a);processes.append(p);logs.append(log)
        a.command(f'RUN_TO {sym["introscreen"]//2}');a.wait();a.frames(25)
        a.command('SET_INPUT 0 16 2');a.frames(2);a.command('SET_INPUT 0 0 20');a.frames(20)
        a.command('SET_INPUT 0 8 2');a.command(f'RUN_TO {sym["ZNetworkBegin"]//2}');a.wait()
        probe(i,'ON');a.command('STACK_PROBE CLEAR');a.command('SET_INPUT 0 0 1')
        a.command('STEP_INTO');a.wait()
    for field in range(5000):
        now+=17
        for i,a in enumerate(apis):
            # Different physical samples ensure delayed packets cause real corrections.
            keys=(64 if (field//17+i)%2 else 128)|((16 if (field//29+i)%2 else 32))|2048
            if field%43==0:keys|=1024
            a.command(f'SET_INPUT 0 {keys} 1');a.frames(1);probe(i)
            serial=read(i,'un_uart',42);state=net(i)
            if serial[34]==3 and not ack[i]:probe(i,'ACK 1');ack[i]=field+3
            if ack[i] and field>=ack[i] and not entered[i]:
                probe(i,'ACK 0');probe(i,'RX '+' '.join(map(str,record(0x80,[85,78,4,2,255,1,0,13,12,40]))));entered[i]=True
            assert state['phase']!=6,(i,field,state,serial.hex())
            latest[i]=state['frame'];max_depth=max(max_depth,state['replay_end']-state['frame'] if state['phase']==5 else 0)
        lib.fixture_poll(now)
        for i in range(2):
            data=[]
            while (b:=lib.fixture_take(i))>=0:data.append(b)
            if data:
                if i==0 and latest[0]>35 and not dropped:dropped=True
                else:probe(i,'RX '+' '.join(map(str,data)))
            confirmed=lib.fixture_confirmed(i)
            for frame in range(fetched[i]+1,confirmed+1):
                raw=apis[i].memory('SPIRAM',(frame&7)*1024,8+size)
                if raw[:2]!=b'RZ' or int.from_bytes(raw[2:6],'little')!=frame:
                    raise AssertionError(('missing confirmed snapshot',i,frame,confirmed,latest,raw[:8].hex()))
                seen[i][frame]=raw[8:];fetched[i]=frame
                if frame in seen[i^1]:
                    assert raw[8:]==seen[i^1][frame],('DESYNC',frame,[j for j,(x,y) in enumerate(zip(raw[8:],seen[i^1][frame])) if x!=y][:20])
                    compared.add(frame)
        if started_field is None and min(latest)>0:started_field=field
        if field%100==0:print('fields',field,'net',[net(i) for i in range(2)],'compared',len(compared),flush=True)
        if len(compared)>=300 and all(net(i)['rollbacks']>=5 for i in range(2)):break
    assert len(compared)>=300 and dropped and all(net(i)['rollbacks']>=5 for i in range(2)),[net(i) for i in range(2)]
    stacks=[a.command('STACK_PROBE') for a in apis]
    gaps=[s['minimum_sp']+1-(sym['__bss_end']&65535) for s in stacks]
    assert min(gaps)>0,gaps
    result=dict(passed=True,compared_frames=len(compared),net=[net(i) for i in range(2)],max_rollback_depth=max_depth,
        lost_reply_recovered=dropped,uart_overruns=0,stack_gap=gaps,hardware_tested=False,
        simulation_steps_per_video_field=min(latest)/max(1,field-started_field),snapshot_bytes=size)
    result['timing_note']='Endpoint replies are serviced once per video field in this fixture; this rate is not a hardware benchmark.'
    apis[0].screenshot(D/'online.png')
    (D/'results.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result),flush=True)
finally:
    for a,p,log in zip(apis,processes,logs):close(a,p,log)
