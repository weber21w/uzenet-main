"""Paired real AVR ROMs and real firmware endpoints, with timed UART/PA7.
The peer link is modeled locally, not public matchmaking or physical Wi-Fi.
"""
import ctypes as C,json,shutil,struct
from avr_test_utils import *
F=R.parents[1]/'custom-firmware';D=R/'build/live-respawn';D.mkdir(exist_ok=True)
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
count=1;lib.fixture_reset(count)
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
    for field in range(220):
        now+=17
        for i,a in enumerate(apis):
            if field<300*i or (left and i==0):continue
            keys=8 if net(i)["phase"]==3 and field%30<15 else (64 if (field//17+i)%2 else 128)|2048
            a.command(f'SET_INPUT 0 {keys} 1');a.frames(1);probe(i)
            serial=read(i,'un_uart',42);state=net(i)
            if serial[34]==3 and not ack[i]:probe(i,'ACK 1');ack[i]=field+3
            if ack[i] and field>=ack[i] and not entered[i]:
                probe(i,'ACK 0');probe(i,'RX '+' '.join(map(str,record(0x80,[85,78,4,2,255,1,0,13,12,40]))));entered[i]=True
            assert state['phase']!=6,(i,field,state,serial.hex(),read(i,'znet',44).hex())
        states=[net(i) for i in range(count)]
        if field==100:
            assert states[0]['phase']==4 and states[0]['received']==0,states
            apis[0].command(f'WRITE_MEM SRAM {sym["world"]&4095} 0')
            apis[0].command(f'WRITE_MEM SRAM {(sym["world"]+12)&4095} 210 4')
        if field==110:
            value=read(0,'world',14)
            assert value[0]==3 and value[12:14]==bytes([210,4]),value.hex()
        lib.fixture_poll(now)
        for i in range(count):
            data=[]
            while (b:=lib.fixture_take(i))>=0:data.append(b)
            if data:
                if i==0 and states[0]['received']>20 and not dropped:dropped=True
                else:probe(i,'RX '+' '.join(map(str,data)))
        if field%100==0:print('fields',field,'net',states,flush=True)
    stacks=[a.command('STACK_PROBE') for a in apis]
    gaps=[s['minimum_sp']+1-(sym['__bss_end']&65535) for s in stacks]
    assert min(gaps)>=24,gaps
    result=dict(passed=True,automatic_respawn=True,score_preserved=True,solo_simulation=True,net=states,stack_gap=gaps,hardware_tested=False)
    apis[0].screenshot(D/'online.png')
    (D/'results.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result),flush=True)
finally:
    for a,p,log in zip(apis,processes,logs):close(a,p,log)
