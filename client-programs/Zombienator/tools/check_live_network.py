"""Paired real AVR ROMs and real firmware endpoints, with timed UART/PA7.
The peer link is modeled locally, not public matchmaking or physical Wi-Fi.
"""
import ctypes as C,json,shutil,struct
from avr_test_utils import *
F=R.parents[1]/'custom-firmware';D=R/('build/live-network-'+os.environ.get('PLAYERS','2'));D.mkdir(exist_ok=True)
subprocess.run(['cc','-std=c99','-O2','-Wall','-Wextra','-fPIC','-shared','-I'+str(F/'include'),
    *[str(F/'src'/('un_'+n+'.c')) for n in ('wire','endpoint','services','game','client','direct','relay','pace','oob')],
    str(F/'tests/relay_crypto.c'),str(R/'tests/live_peer_fixture.c'),'-lcrypto','-o',str(D/'peer.so')],check=True)
lib=C.CDLL(str(D/'peer.so'))
sym=symbols(R/'build/ZOMBNET.elf')
size=int(next(x.split()[1] for x in subprocess.check_output(['avr-nm','-S',str(R/'build/ZOMBNET.elf')],text=True).splitlines() if x.split()[-1]=='world'),16)
def record(kind,payload):
    data=bytes([kind])+bytes(payload);crc=0
    for b in data:
        crc^=b
        for _ in range(8):crc=((crc<<1)^(7 if crc&128 else 0))&255
    return bytes([126])+b''.join(bytes([125,b^32]) if b in (125,126) else bytes([b]) for b in data+bytes([crc]))+bytes([126])
count=int(os.environ.get('PLAYERS','2'));lib.fixture_reset(count)
apis=[];processes=[];logs=[];now=0;ack=[0]*count;entered=[False]*count;dropped=False
hold_start=None;hold_frames=None;held=False;left=False;leave_frames=None

def read(i,name,n):return apis[i].memory('SRAM',sym[name],n)
def net(i):
    return dict(zip(('frame','rx_frame','sent','received','phase','error','seat','op'),struct.unpack('<IIHHBBBB',read(i,'znet',16))))
def probe(i,extra=''):
    p=apis[i].command('NET_PROBE '+extra)
    assert not p['overrun'],(i,p,net(i))
    for b in p['tx']:lib.fixture_byte(i,b,now)
    return p
try:
    for i in range(count):
        folder=D/str(i);folder.mkdir(exist_ok=True)
        a,p,log=launch(folder,R/'default/ZOMBNET.UZE');apis.append(a);processes.append(p);logs.append(log)
        a.command(f'RUN_TO {sym["introscreen"]//2}');a.wait();a.frames(25)
        for _ in range(1):
            a.command('SET_INPUT 0 16 2');a.frames(2);a.command('SET_INPUT 0 0 20');a.frames(20)
        a.command('SET_INPUT 0 8 2');a.command(f'RUN_TO {sym["ZNetworkBegin"]//2}');a.wait()
        probe(i,'ON');a.command('STACK_PROBE CLEAR');a.command('SET_INPUT 0 0 1')
        a.command('STEP_INTO');a.wait()
    for field in range(7000):
        now+=17
        for i,a in enumerate(apis):
            if field<300*i or (left and i==0):continue
            if os.environ.get('DEBUG_REPLY') and field==3000:a.command(f'WATCH SET 0 SRAM W {(sym["znet"]+13)&4095}')
            keys=8 if net(i)["phase"]==3 and field%30<15 else (64 if (field//17+i)%2 else 128)|2048
            a.command(f'SET_INPUT 0 {keys} 1');a.frames(1);probe(i)
            serial=read(i,'un_uart',42);state=net(i)
            if os.environ.get('DEBUG_REPLY') and field>=3000:
                hit=a.command('WATCH HIT')
                if hit.get('hit'):
                    print('REPLY_WATCH',i,field,hit,a.command('READ_REGS'),read(i,'znet',36).hex(),serial.hex(),flush=True)
                    raise RuntimeError('Reply diagnostic captured')
            if serial[34]==3 and not ack[i]:probe(i,'ACK 1');ack[i]=field+3
            if ack[i] and field>=ack[i] and not entered[i]:
                probe(i,'ACK 0');probe(i,'RX '+' '.join(map(str,record(0x80,[85,78,4,2,255,1,0,13,12,40]))));entered[i]=True
            assert state['phase']!=6,(i,field,state,serial.hex(),read(i,'znet',44).hex())
        states=[net(i) for i in range(count)]
        if hold_start is None and min(s['received'] for s in states)>40:
            hold_start=field;hold_frames=[s['frame'] for s in states];lib.fixture_hold(now+1700)
        if hold_start is not None and not held and field>=hold_start+90:
            assert all(s['frame']-f>=70 for s,f in zip(states,hold_frames)),(states,hold_frames)
            held=True
        if count==4 and not left and min(s['received'] for s in states)>150:
            lib.fixture_leave(0);left=True;leave_frames=[s['frame'] for s in states]
        lib.fixture_poll(now)
        for i in range(count):
            data=[]
            while (b:=lib.fixture_take(i))>=0:data.append(b)
            if data:
                if i==0 and states[0]['received']>20 and not dropped:dropped=True
                else:probe(i,'RX '+' '.join(map(str,data)))
        if field%100==0:print('fields',field,'net',states,flush=True)
        if held and min(s['received'] for s in (states[1:] if left else states))>=300 and (count==2 or (left and min(s['frame']-f for s,f in zip(states[1:],leave_frames[1:]))>=100)):break
    assert held and dropped and min(s['received'] for s in states[1:])>=300,states
    if count==4:
        assert left
        assert all(read(i,'znet',36)[33:35]==bytes([14,1]) for i in range(1,count))
    stacks=[a.command('STACK_PROBE') for a in apis]
    gaps=[s['minimum_sp']+1-(sym['__bss_end']&65535) for s in stacks]
    assert min(gaps)>=24,gaps
    result=dict(passed=True,players=count,net=states,local_simulation_continued_during_stall=held,
        lost_reply_recovered=dropped,uart_overruns=0,stack_gap=gaps,hardware_tested=False,staggered_late_joins=True,host_left=left)
    apis[0].screenshot(D/'online.png')
    (D/'results.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result),flush=True)
finally:
    for a,p,log in zip(apis,processes,logs):close(a,p,log)
