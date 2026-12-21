"""Exercise two built EX ROMs with SFA2's UART timing probe and real endpoints.

Requires the private emulator already built by Amoebax's check_network_avr.py.
Does not modify the emulator, firmware, SFA2 or Amoebax sources.
"""
from pathlib import Path
import ctypes as C
import json, os, shutil, socket, struct, subprocess, sys, time
import argparse
import statistics
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--kill-seat',type=int,choices=(0,1))
parser.add_argument('--delay-terminal-reply',action='store_true')
parser.add_argument('--rom-dir',type=Path)
parser.add_argument('--prediction',action='store_true',help='Inspect predicted views and force a held reply')
parser.add_argument('--late-join',action='store_true',help='Start the second console after 80 host simulation steps')
args=parser.parse_args()
injected=[False,False]
held_reply=[]
release_field=None
ROOT=Path(__file__).resolve().parents[1]
ROM=args.rom_dir.resolve() if args.rom_dir else ROOT/'default'
SFA=ROOT.parent/'SFA2'
FW=Path(os.environ.get('UZENET_FIRMWARE', ROOT.parents[2]/'uzenet-master/custom-firmware'))
OUT=ROOT/'default'/os.environ.get('COTD_NET_TEST_OUT','network-test')
OUT.mkdir(exist_ok=True)
sys.path.insert(0,str(SFA/'tools'))
from emulator_api import Api
from test_uzenet import record
EMULATOR=ROOT.parent/'Amoebax/default/network-test/emulator/cuzebox'

def run(*args): return subprocess.check_output(list(map(str,args)),cwd=ROOT,text=True)
run('avr-objcopy','-O','binary','-R','.eeprom',ROM/'CatacombsOfTheDamned.elf',OUT/'application.bin')
binary=(OUT/'application.bin').read_bytes()
assert len(binary)<=61440, 'application exceeds ROM capacity'
assert (ROM/'CATACMEX.UZE').read_bytes()[512:512+len(binary)]==binary, 'ELF and ROM differ'
raw=run('avr-nm','-S',ROM/'CatacombsOfTheDamned.elf')
symbols={};sizes={}
for line in raw.splitlines():
    p=line.split()
    if len(p) in (3,4):
        symbols[p[-1]]=int(p[0],16)
        if len(p)==4:sizes[p[-1]]=int(p[1],16)
fields=['serial.phase','state','error','slot','seed','names','view.pose','view.count','view.delay','active','ready']
(OUT/'layout.c').write_text('#include <stddef.h>\n#include "UzeNet.c"\nconst unsigned short offsets[]={'+','.join('offsetof(UzeNetRuntime,'+x+')' for x in fields)+',CNET_INPUT,CNET_JOIN_HOLD};\n')
run('avr-gcc','-mmcu=atmega644','-Os','-DWITH_UZENET=1','-DVIDEO_MODE=23','-DF_CPU=28636360UL','-fdata-sections',
    '-I'+str(ROOT),'-I'+str(ROOT.parents[1]/'kernel'),'-I'+str(FW/'client'),'-I'+str(FW/'include'),'-c',OUT/'layout.c','-o',OUT/'layout.o')
run('avr-objcopy','-O','binary','-j','.rodata.offsets',OUT/'layout.o',OUT/'layout.bin')
layout=dict(zip(fields+['input_state','join_hold'],struct.unpack('<'+'H'*(len(fields)+2),(OUT/'layout.bin').read_bytes())))
run('gcc','-std=c99','-O2','-shared','-fPIC','-I'+str(FW/'include'),
    *[FW/f'src/un_{n}.c' for n in ('wire','endpoint','services','game','client','direct','relay','pace','oob')],
    FW/'tests/relay_crypto.c',ROOT/'Tools/cotd_network_peer_fixture.c','-lcrypto','-o',OUT/'peer.so')
peer=C.CDLL(str(OUT/'peer.so'));peer.fixture_reset()
apis=[];procs=[];logs=[]
at_step=[0,0];at_buf=[bytearray(),bytearray()];reply=[bytearray(),bytearray()]
entered=[False,False];ack=[0,0];now=0;dropped=False
commands=[b'+++',b'AT\r\n',b'AT+UART_CUR=57600,8,1,0,0\r\n',b'AT\r\n',b'AT+CIPSEND\r\n']

def value(i,name,size=1):return int.from_bytes(apis[i].memory('SRAM',symbols[name],size),'little')
def net(i,name):return apis[i].memory('SRAM',symbols['Network_workspace']+layout[name],1)[0]
def probe(i,extra=''):
    p=apis[i].command('NET_PROBE '+extra)
    assert not p['overrun'],(i,p)
    for b in p['tx']:
        if at_step[i]<5:
            divider=int.from_bytes(apis[i].memory('IO',0xc4,2),'little')
            assert divider==(372 if at_step[i]<3 else 61),(i,at_step[i],divider)
            at_buf[i].append(b);assert commands[at_step[i]].startswith(at_buf[i]),(i,at_buf[i])
            if bytes(at_buf[i])==commands[at_step[i]]:
                if at_step[i] in (1,3):reply[i].extend(b'\r\nOK\r\n')
                if at_step[i]==4:reply[i].extend(b'\r\nOK\r\n>')
                at_step[i]+=1;at_buf[i].clear()
        else:peer.fixture_byte(i,b,now)
    return p

try:
    for i in range(2):
        d=OUT/str(i);d.mkdir(exist_ok=True)
        for name in ('CATACMEX.UZE',):shutil.copy2(ROM/name,d/name)
        with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
        (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nSpiRamPagesMode=8\nAudioMasterVolume=0\n')
        log=(d/'emulator.log').open('w');logs.append(log)
        proc=subprocess.Popen([str(EMULATOR),str(d/'CATACMEX.UZE')],cwd=d,
            env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy','SDL_RENDER_DRIVER':'software'},stdout=log,stderr=log)
        procs.append(proc)
        for _ in range(100):
            try:a=Api(port,False);break
            except OSError:assert proc.poll() is None;time.sleep(.1)
        else:raise RuntimeError('emulator startup failed')
        a.sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
        apis.append(a);a.command('LOAD_ROM WAIT '+str(d/'CATACMEX.UZE'))
        a.command('RUN_TO '+str(symbols['Menu_Draw']//2));a.wait()
        for _ in range(2):
            a.command('SET_INPUT 0 32 4');a.frames(4);a.command('SET_INPUT 0 0 4');a.frames(4)
        a.command('SET_INPUT 0 256 4');a.command('RUN_TO '+str(symbols['UzeNet_Start']//2));a.wait()
        probe(i,'ON');a.command('STACK_PROBE CLEAR');a.command('STEP_INTO');a.wait();a.command('SET_INPUT 0 0 1')
        a.command('BREAK SET '+str(symbols['Game_Draw']//2))
    snapshots=[{},{}]
    joined=[0,0]
    join_buffers=[None,None]
    delivered=[None,None]
    reply_wait_ms=[]
    view_cost_ms=[]
    repeated_draws=[0,0]; responsive_draws=[0,0]; previous_view=[None,None]
    prediction_hold=[bytearray(),bytearray()]; prediction_release=[None,None]
    late_started=False; world_fixture=False; collected_cell=None
    incoming=[[],[]]
    state_names=['Game_players','EnemyManager_enemies','Game_stats','Game_floor','Game_globalTickFrame']
    # Particles/camera deliberately use a console-local visual RNG.
    state_names += [n for n in ('Map_level','ProjectileManager_projectiles','Game_simRandomState') if n in sizes]
    for field in range(6000):
        now+=17
        for i,a in enumerate(apis):
            if args.late_join and i==1 and not late_started:
                if value(0,'Game_state')!=3 or value(0,'Game_globalTickFrame',2)<80:continue
                late_started=True
            # Different physical input per console, deterministic seat mapping.
            keys=(64 if (field//45+i)%2 else 128) | (256 if field%13==0 else 0)
            if args.prediction:keys=(64 if (field//8+i)%2 else 128) | 16
            if args.late_join and i==0 and value(i,'Game_globalTickFrame',2)==0:keys=1 # B: start alone
            if value(i,'Game_state') != 3:keys=0
            a.command(f'SET_INPUT 0 {keys} 1');a.frames(1)
            probe(i)
            if reply[i]:probe(i,'RX '+' '.join(map(str,reply[i])));reply[i].clear()
            if net(i,'serial.phase')==3 and not ack[i]:probe(i,'ACK 1');ack[i]=field+3
            if ack[i] and field>=ack[i] and not entered[i]:
                probe(i,'ACK 0');probe(i,'RX '+' '.join(map(str,record(0x80,[85,78,4,2,255,1,0,7,6,40]))));entered[i]=True
            state=value(i,'Game_state')
            if net(i,'ready')&2:delivered[i]=None # Admission intentionally freezes gameplay.
            assert state != 6 and (args.kill_seat is not None or state != 7),(i,field,net(i,'error'),net(i,'state'),value(i,'Game_linkFailureReason'),incoming[i][-8:])
            at_draw=(a.command('READ_REGS')['pc'] & 32767)==symbols['Game_Draw']//2
            if args.late_join and i==0 and state==3 and at_draw and not world_fixture and value(i,'Game_globalTickFrame',2)>=30:
                # Explicit already-collected-pickup fixture on the host only.
                # The joining console must receive this modified map and stats,
                # not regenerate them from the initial seed.
                packed=bytearray(a.memory('SRAM',symbols['Map_level'],384))
                for cell in range(768):
                    index,shift=cell//2,(cell&1)*4
                    if (packed[index]>>shift)&15==6:
                        packed[index]&=~(15<<shift);collected_cell=cell;break
                else:raise AssertionError('test floor has no coin pickup')
                a.command('WRITE_MEM SRAM '+str(symbols['Map_level']&4095)+' '+' '.join(map(str,packed)))
                stats=bytearray(a.memory('SRAM',symbols['Game_stats'],sizes['Game_stats']));stats[-1]=1
                a.command('WRITE_MEM SRAM '+str(symbols['Game_stats']&4095)+' '+' '.join(map(str,stats)))
                world_fixture=True
            if (state==1 or net(i,'state')==layout['join_hold']) and at_draw:
                names=a.memory('SRAM',symbols['Network_workspace']+layout['names'],50)
                if names[:25].rstrip(b'\0')==b'LEE WEBER 12345678901234' and names[25:].rstrip(b'\0')==b'PLAYER TWO':
                    joined[i]+=1
                    if joined[i]==30:
                        join_buffers[i]=a.memory('SRAM',symbols['sBuffer'],1024)
                        a.screenshot(OUT/f'join-player-{i+1}.png')
            if state==3 and at_draw and net(i,'active')==3 and not (net(i,'ready')&2) and net(i,'state')>=layout['input_state']-1:
                if delivered[i] is not None:
                    cycle=a.command('READ_REGS')['cycle']
                    reply_wait_ms.append(((cycle-delivered[i])&0xffffffff)/28636.36)
                    delivered[i]=None
                assert value(i,'Game_runMode') == 2, 'must exercise Uzenet, not single-player'
                frame=value(i,'Game_globalTickFrame',2)
                current=b''.join(a.memory('SRAM',symbols[n],sizes[n]) for n in state_names)
                # A waiting frame can now draw repeatedly. Capture it once;
                # the deliberate death injection below changes frame 60 after
                # that capture and must not replace its pre-injection snapshot.
                if frame not in snapshots[i]:snapshots[i][frame]=current
                elif not (args.kill_seat is not None and frame==60 and injected[i]):
                    assert current==snapshots[i][frame], ('state changed without a grant',i,frame)
                if frame in snapshots[i^1]:
                    assert snapshots[i][frame]==snapshots[i^1][frame], ('desync',i,frame)
                if args.kill_seat is not None and frame==60 and not injected[i]:
                    # Identical combat fixture at the same completed frame on
                    # each AVR. The real projectile update performs the kill.
                    victim=args.kill_seat
                    players=bytearray(a.memory('SRAM',symbols['Game_players'],sizes['Game_players']))
                    players[victim*16+14]=1
                    x,y=struct.unpack_from('<hh',players,victim*16)
                    a.command('WRITE_MEM SRAM '+str(symbols['Game_players']&4095)+' '+' '.join(map(str,players)))
                    projectile=struct.pack('<hhBBB',x-64,y,0,2,254 if victim==0 else 255)
                    a.command('WRITE_MEM SRAM '+str(symbols['ProjectileManager_projectiles']&4095)+' '+' '.join(map(str,projectile)))
                    injected[i]=True
                # The first IN_GAME draw may still be behind the load barrier;
                # prediction starts at PLAY (the state immediately before INPUT).
                if args.prediction and net(i,'state')>=layout['input_state']-1:
                    before=current
                    start=a.command('READ_REGS')['cycle']
                    a.command('BREAK CLEAR ALL')
                    a.command('RUN_TO '+str(symbols['Renderer_Render']//2));a.wait()
                    end=a.command('READ_REGS')['cycle']
                    view_cost_ms.append(((end-start)&0xffffffff)/28636.36)
                    after=b''.join(a.memory('SRAM',symbols[n],sizes[n]) for n in state_names)
                    assert after==before, 'prediction changed shared gameplay state'
                    camera=a.memory('SRAM',symbols['Renderer_camera'],5)
                    pose=a.memory('SRAM',symbols['Network_workspace']+layout['view.pose'],16)
                    assert camera==pose[:5], 'render must use predicted position and angle'
                    assert net(i,'view.count')<=net(i,'view.delay')+1
                    x,y=struct.unpack_from('<hh',camera)
                    packed=a.memory('SRAM',symbols['Map_level'],384)
                    for dx,dy in ((-48,-48),(48,-48),(48,48),(-48,48)):
                        cx,cy=(x+dx)>>8,(y+dy)>>8
                        assert 0<=cx<32 and 0<=cy<24
                        cell=(packed[(cy*32+cx)//2]>>(4*(cx&1)))&15
                        assert cell<10, ('camera entered blocked cell',i,frame,cx,cy,cell)
                    old=previous_view[i]
                    if old and old[0]==frame:
                        repeated_draws[i]+=1
                        if old[1]!=camera:responsive_draws[i]+=1
                    previous_view[i]=(frame,camera)
            if at_draw:
                a.command('BREAK CLEAR ALL');a.command('STEP_INTO');a.wait()
                a.command('BREAK SET '+str(symbols['Game_Draw']//2))
        peer.fixture_poll(now)
        for i in range(2):
            data=[]
            while (b:=peer.fixture_take(i))>=0:data.append(b)
            # Admission resets the transport frame to 64. Delay a gameplay RUN,
            # rather than mistaking a JOIN response for input frame 45.
            if (args.prediction and value(i,'Game_state')==3 and
                value(i,'Game_globalTickFrame',2)>=45 and net(i,'active')==3 and
                not (net(i,'ready')&2) and net(i,'state')==layout['input_state']):
                if data and prediction_release[i] is None:prediction_release[i]=field+24
                if prediction_release[i] is not None and field<prediction_release[i]:
                    prediction_hold[i].extend(data);data=[]
                elif prediction_hold[i]:
                    data=list(prediction_hold[i])+data;prediction_hold[i].clear()
            if args.delay_terminal_reply and i==args.kill_seat and injected[i]:
                if data and release_field is None:release_field=field+8
                if release_field is not None and field<release_field:
                    held_reply.extend(data);data=[]
                elif held_reply:
                    data=held_reply+data;held_reply=[]
            if data:
                incoming[i].append((field,net(i,'state'),bytes(data).hex()))
                if i==0 and peer.fixture_frame(i)>30 and not dropped:dropped=True
                else:
                    if value(i,'Game_state')==3 and net(i,'state')==layout['input_state'] and delivered[i] is None:
                        delivered[i]=apis[i].command('READ_REGS')['cycle']
                    probe(i,'RX '+' '.join(map(str,data)))
        if field%100==0:print('AVR fields',field,'states',[value(i,'Game_state') for i in range(2)],'net',[net(i,'state') for i in range(2)],'ticks',[peer.fixture_frame(i) for i in range(2)],flush=True)
        if args.kill_seat is not None:
            if all(value(i,'Game_state')==5 for i in range(2)):break
        elif len(snapshots[0].keys() & snapshots[1].keys())>=180:break
    common=sorted(snapshots[0].keys() & snapshots[1].keys())
    assert len(common)>(50 if args.kill_seat is not None else 150),(len(common),[peer.fixture_frame(i) for i in range(2)])
    for f in common:assert snapshots[0][f]==snapshots[1][f],('desync',f)
    stacks=[a.command('STACK_PROBE') for a in apis]
    gaps=[s['minimum_sp']+1-(symbols['__bss_end']&65535) for s in stacks]
    assert min(gaps)>0,gaps
    assert at_step==[5,5] and dropped
    assert min(joined)>=30, ('both names must be visible before gameplay',joined)
    assert join_buffers[0]==join_buffers[1] and any(join_buffers[0]), 'join screens must match'
    if args.kill_seat is not None:
        assert all(injected)
        assert all(value(i,'Game_state')==5 for i in range(2)), 'both must reach game over'
        assert all(peer.fixture_barriers(i)>=2 for i in range(2)), 'terminal fence missing'
        for i in range(2):
            assert value(i,'Game_localPlayerId')==i
            assert value(i,'Game_stats')==5, 'death must be attributed to a player'
            hp=apis[i].memory('SRAM',symbols['Game_players'],32)
            assert hp[args.kill_seat*16+14]==0 and hp[(args.kill_seat^1)*16+14]>0
    result=dict(passed=True,compared_frames=len(common),lost_reply_recovered=dropped,uart_overruns=0,
                stack_gap=gaps,hardware_tested=False,backend='two AVR ROMs / real ESP endpoint / modeled peer transport')
    result['killed_seat']=args.kill_seat
    result['delayed_terminal_reply']=args.delay_terminal_reply
    result['late_join']=args.late_join
    if args.late_join:
        assert late_started and world_fixture
        assert common[0]>=80, common[:3]
        for a in apis:
            packed=a.memory('SRAM',symbols['Map_level'],384)
            assert ((packed[collected_cell//2]>>(4*(collected_cell&1)))&15)==0
            assert a.memory('SRAM',symbols['Game_stats'],sizes['Game_stats'])[-1]>=1
        result['host_world_changes_preserved']=True
    result['join_screen_draws']=joined
    result['reply_to_draw_ms']=dict(samples=len(reply_wait_ms),median=statistics.median(reply_wait_ms),
        p95=sorted(reply_wait_ms)[int((len(reply_wait_ms)-1)*.95)],maximum=max(reply_wait_ms))
    if args.prediction:
        assert all(x is not None for x in prediction_release), 'must hold actual gameplay input replies'
        assert min(repeated_draws)>0 and min(responsive_draws)>0, (repeated_draws,responsive_draws)
        result['prediction']=dict(held_gameplay_reply_fields=24,waiting_draws=repeated_draws,responsive_waiting_draws=responsive_draws,
            setup_ms=dict(median=statistics.median(view_cost_ms),maximum=max(view_cost_ms)),
            shared_state_unchanged=True,wall_collision_passed=True)
    name='results.json' if args.kill_seat is None else f'death-seat-{args.kill_seat}.json'
    (OUT/name).write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result),flush=True)
finally:
    for a in apis:a.close()
    for p in procs:
        p.terminate()
        try:p.wait(timeout=5)
        except subprocess.TimeoutExpired:p.kill();p.wait()
    for log in logs:log.close()
