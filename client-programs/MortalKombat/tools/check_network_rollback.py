"""Two AVR instances, actual ESP endpoint, UART/PA7 and different local pacing.

Run in WSL. This checks rollback through actual AVR code and ESP protocol, not hardware.
"""
import ctypes as C
import hashlib,json,os,shutil,socket,subprocess,time
from pathlib import Path
from emulator_api import Api

R=Path(__file__).resolve().parents[1];O=R/'build/actors';socket_mode=os.environ.get('MK_NET_SOCKET','')
target_checks=int(os.environ.get('MK_NET_CHECKPOINTS','20'));assert 20<=target_checks<=100
D=O/('network-socket-'+socket_mode if socket_mode else 'rollback-test');D.mkdir(exist_ok=True)
report_path=O/(('network-socket-'+socket_mode if socket_mode else 'rollback-game')+'-checks.json')
report_path.unlink(missing_ok=True)  # A failed rerun must not leave an old PASS.
from project_paths import FIRMWARE,EMULATOR
N=FIRMWARE.resolve()
EMU=Path(os.environ.get('MK_NET_EMULATOR',str(EMULATOR)))
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
if socket_mode:
    from network_socket_peer import SocketPeer
    lib=SocketPeer(D,N,direct=socket_mode=='direct');lib.fixture_reset()
else:
    subprocess.run(['cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-fPIC','-shared','-I'+str(N/'include'),
        *[str(N/'src'/('un_'+n+'.c')) for n in ('wire','endpoint','services','game','client','direct','relay','pace','oob')],
        str(N/'tests/relay_crypto.c'),str(R/'tools/rollback_peer_fixture.c'),'-lcrypto','-o',str(D/'peer.so')],check=True)
    lib=C.CDLL(str(D/'peer.so'));lib.fixture_reset()
apis=[];processes=[];logs=[];seen=[{},{}];steps=[0,0];ack=[0,0];entered=[False,False];playing=[False,False];selection_frames=[None,None];lobby_ready_masks=set();waiting_verified=False
now=matched=0;dropped=burst=False;stall_start=None;stack=[];rematched=[False,False]
fields={'mk_x':2,'mk_action':2,'mk_action_tick':2,'mk_fighter':2,'mk_roster':2,'mk_damage':4,
 'damage_fraction':2,'position_fraction':2,'mk_round_state':1,'mk_round_tick':2,'mk_round_wins':2,
 'mk_round_winner':1,'mk_timer':1,'clock_fraction':1,'mk_stance':2,'mk_jump_height':2,'mk_launch_height':2,
 'mk_skill_step':2,'mk_skill_tick':2,'mk_projectile':2,'mk_projectile_x':4,'mk_projectile_age':2,
 'mk_contact_hold':2,'mk_guard_stun':2,'mk_throw_owner':1,'mk_throw_tick':1,'mk_game_ticks':2,
 'mk_camera':1,'mk_fatality':1,'mk_fatal_tick':2,'mk_ending_step':2,'mk_ending_tick':2,'mk_ending_done':2,
 'motion_history':4,'previous':4,'mk_hit_latched':2,'teleport_x':4,'jump_action':2}
rom=(O/'MK.bin').read_bytes();count=rom[sym['net_state_count']];ranges=[]
for index in range(count):
 a,n=int.from_bytes(rom[sym['net_state']+index*3:sym['net_state']+index*3+2],'little'),rom[sym['net_state']+index*3+2]
 ranges.append((a,n))
assert sum(n for a,n in ranges)<=512

def read(i,n,k=1):return apis[i].memory('SRAM',sym[n],k)
def put(i,n,v):apis[i].command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v)))
def record(kind,payload):
    data=bytes([kind])+bytes(payload);v=0
    for b in data:
        v^=b
        for _ in range(8):v=((v<<1)^(7 if v&128 else 0))&255
    return bytes([126])+b''.join(bytes([125,b^32]) if b in (125,126) else bytes([b]) for b in data+bytes([v]))+bytes([126])
def probe(i,cmd=''):
    v=apis[i].command('NET_PROBE '+cmd);assert not v['overrun'],(i,now,v,read(i,'un_uart',42).hex(),read(i,'network',3).hex(),apis[i].command('READ_REGS'),apis[i].memory('SRAM',0xc0,7).hex())
    for b in v['tx']:lib.fixture_byte(i,b,now)
    return v
def physical(i,t):
    if t<150:return 0
    t%=150
    if t<35:return 128 if not i else 64
    if t<42:return 32|512
    if t<65:return 1024
    if t<80:return 2048
    if t<95:return 16
    if t<115:return 256
    return 64 if not i else 128
def arm(a,i):
    a.command(f'BREAK SET {sym["mk_network_checked"]//2}')
    if not playing[i]:
        for label in ('mk_network_play','mk_front_presented'):a.command(f'BREAK SET {sym[label]//2}')
def start_menu(i,a):
    for buttons in (32,0,32,0):
        a.command(f'SET_INPUT 0 {buttons} 4');a.frames(4)
    a.command('SET_INPUT 0 8 4');a.command(f'RUN_TO {sym["mk_network_begin"]//2}');a.wait()
    probe(i,'ON');a.command('STACK_PROBE CLEAR');arm(a,i);a.command('STEP_INTO')
def menu_input(i,frame):
    if i==0:
        if 3<=frame<5:return 32
        if 7<=frame<9 or 11<=frame<13:return 128
        if frame>=20:return 256
    else:
        if 3<=frame<5 or 7<=frame<9:return 128
        if frame>=30:return 256
    return 0
try:
    for i in range(2):
        folder=D/str(i);folder.mkdir(exist_ok=True);rom=folder/'MORTALK1.UZE';rom.unlink(missing_ok=True);rom.hardlink_to(O/'MORTALK1.UZE')
        with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
        (folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\nAudioMasterVolume=0\n')
        log=(folder/'emulator.log').open('w');logs.append(log)
        p=subprocess.Popen([str(EMU),str(rom)],cwd=folder,env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'},stdout=log,stderr=log);processes.append(p)
        for _ in range(150):
            try:a=Api(port,False);break
            except OSError:assert p.poll() is None;time.sleep(.1)
        else:raise RuntimeError('emulator startup')
        apis.append(a);a.command(f'RUN_TO {sym["mk_front_ready"]//2}');a.wait()
        if i==0:start_menu(i,a)
    for field in range(target_checks*900):
        now+=17
        if stall_start is None and min(steps)>=3:stall_start=field
        for i,a in enumerate(apis):
            if i==1:
                if field<180:continue
                if field==180:
                    ui=json.loads((O/'frontend.json').read_text())['network_ui']
                    assert read(0,'mk_net_active')==b'\0' and read(0,'mk_front_state')==b'\1'
                    assert int.from_bytes(read(0,'mk_front_image',2),'little')==ui['wait_image']
                    assert read(0,'walk_missed')==b'\0'
                    table=read(0,'walk_scanrows',387)
                    assert [int.from_bytes(table[k:k+3],'big') for k in range(0,384,3)]==[ui['wait_offset']+80*y for y in range(128)]
                    waiting_verified=True;print('waiting card verified',flush=True);start_menu(i,a)
            # Stop one console's UART/CPU for 90 fields while the other waits.
            if i==1 and stall_start is not None and stall_start<=field<stall_start+90:continue
            buttons=physical(i,int.from_bytes(read(i,'mk_game_ticks',2),'little')) if playing[i] else menu_input(i,read(i,'network',4)[2])
            a.command(f'SET_INPUT 0 {buttons} 10');a.frames(1)
            # CUzeBox exposes an unmasked PC after relative branches; AVR uses 15 bits.
            pc=a.command('READ_REGS')['pc']&0x7fff
            if not playing[i] and pc==sym['mk_front_presented']//2:
                if read(i,'mk_front_state') in (b'\2',b'\3'):
                    ready=read(i,'mk_select_ready')[0];lobby_ready_masks.add(ready)
                    assert read(i,'network',4)[1]==i and read(i,'walk_missed')==b'\0'
                    table=read(i,'walk_scanrows',387);ui=json.loads((O/'frontend.json').read_text())['network_ui']
                    assert int.from_bytes(table[336:339],'big')==ui['strips_offset']+(i*4+ready)*1280
                a.command('BREAK CLEAR ALL');a.command('STEP_INTO');a.wait();arm(a,i)
            if not playing[i] and pc==sym['mk_network_play']//2:
                assert read(i,'mk_fighter',2)==bytes([6,2]),('shared selection',i,read(i,'mk_fighter',2).hex())
                selection_frames[i]=read(i,'network',4)[2];playing[i]=True
                a.command('BREAK CLEAR ALL');a.command('STEP_INTO');a.wait();arm(a,i)
                print('shared selection',i,selection_frames[i],flush=True)
            # LTO can merge the zero-byte label with the ordinary-frame exit.
            # Only frame multiples of 64 have completed UM_CHECK here.
            if pc==sym['mk_network_checked']//2 and read(i,'network',4)[2]%64==0:
                ram=a.memory('SRAM',0,4096);ram+=ram
                assert not ram[sym['walk_missed']&4095],('scanout deadline',i,steps[i],{n:read(i,n,k).hex() for n,k in [('mk_deadline_work',1),('mk_fatality',1),('mk_fatal_tick',2),('mk_round_state',1),('mk_round_tick',2),('mk_match_done',1)]})
                values={str(a):ram[a&4095:(a&4095)+n].hex() for a,n in ranges}
                f=steps[i]
                assert int.from_bytes(read(i,'mk_game_ticks',2),'little')==(f+1)*64-selection_frames[i],('duplicate checkpoint',i,f,read(i,'mk_game_ticks',2).hex())
                seen[i][f]=values;steps[i]+=1
                if f>13 and read(i,'mk_fatality')==b'\0' and read(i,'mk_round_wins',2)==bytes(2):rematched[i]=True
                if f in seen[i^1]:
                    other=seen[i^1].pop(f);current=seen[i].pop(f)
                    assert current==other,('confirmed desync',f,{k:(current[k],other[k]) for k in current if current[k]!=other[k]})
                    matched+=1;print('confirmed',matched*64,flush=True)
                if f==5:
                    for n,v in {'mk_fatality':[1],'mk_fatal_tick':[0,0],'mk_round_state':[8],'mk_round_winner':[0],
                                'mk_round_wins':[1,0],'mk_damage':[0,0,100,0],'mk_action':[0,0],'mk_stance':[0,0],
                                'mk_jump_height':[0,0],'mk_launch_height':[0,0],'mk_projectile':[0,0]}.items():put(i,n,v)
            if pc==sym['mk_network_checked']//2:
                a.command('BREAK CLEAR ALL');a.command('STEP_INTO');a.wait();arm(a,i)
            probe(i)
            phase=read(i,'un_uart',42)[34]
            if phase==3 and not ack[i]:probe(i,'ACK 1');ack[i]=field+3
            if ack[i] and field>=ack[i] and not entered[i]:
                probe(i,'ACK 0');probe(i,'RX '+' '.join(map(str,record(0x80,[85,78,4,2,255,1,0,13,12,40]))));entered[i]=True
            if phase==7 or read(i,'mk_net_failed')[0]:
                diagnostic=dict(peer=i,field=field,phase=phase,network=read(i,'network',4).hex(),uart=read(i,'un_uart',100).hex(),
                    peers=[{n:read(j,n,k).hex() for n,k in [('mk_game_ticks',2),('mk_fatal_tick',2),('mk_round_state',1),('mk_net_repairs',2)]} for j in range(2)],
                    endpoint=[[lib.lib.fixture_diagnostic(j,k) for k in range(12)] for j in range(2)] if socket_mode else None,
                    transport=lib.counts if socket_mode else None)
                (D/'failure.json').write_text(json.dumps(diagnostic,indent=2))
                raise AssertionError(('network fault',diagnostic))
        lib.fixture_poll(now)
        for i in range(2):
            data=[]
            while True:
                b=lib.fixture_take(i)
                if b<0:break
                data.append(b)
            if data:
                if i==0 and steps[i]>=3 and not dropped:dropped=True;continue
                probe(i,'RX '+' '.join(map(str,data)))
        if min(steps)>2 and not burst:probe(0,'RX '+' '.join(map(str,record(0xb0,[125]*24))));burst=True
        if matched>=target_checks:break
        if field%200==0:print('fields',field,'steps',steps,'entered',entered,flush=True)
    assert waiting_verified and all(playing) and selection_frames[0]==selection_frames[1]
    assert {0,1}<=lobby_ready_masks,('missing ready indicators',lobby_ready_masks)
    assert matched>=target_checks and dropped and burst,(matched,steps,[{n:read(i,n,k).hex() for n,k in [('network',3),('mk_fatality',1),('mk_round_state',1),('mk_fatal_tick',2),('walk_error',1),('mk_net_failed',1),('mk_sfx',1),('mk_match_done',1)]} for i in range(2)],[a.command('READ_REGS') for a in apis])
    assert all(rematched),('fatality/rematch missing',rematched)
    assert stall_start is not None and field>=stall_start+90
    repairs=[int.from_bytes(read(i,'mk_net_repairs',2),'little') for i in range(2)]
    assert sum(repairs)>0,('no rollback repairs',repairs)
    assert all(lib.fixture_desync(i)==0 for i in range(2)) if not socket_mode else True
    for i,a in enumerate(apis):
        v=a.command('STACK_PROBE');v['stack_bytes']=0x10ff-v['minimum_sp'];v['gap_bytes']=v['minimum_sp']+1-(sym['__bss_end']&65535)
        assert v['gap_bytes']>=32,v
        assert read(i,'walk_error')==read(i,'walk_missed')==b'\0',(i,read(i,'walk_error').hex(),read(i,'walk_missed').hex())
        stack.append(v)
    for i,a in enumerate(apis):
        a.command('BREAK CLEAR ALL');a.command('SET_INPUT 0 12 120')
        a.command(f'RUN_TO {sym["mk_front_ready"]//2}');a.wait()
        assert read(i,'mk_net_active')==read(i,'mk_net_requested')==b'\0'
        assert read(i,'mk_front_state')==b'\1'
        assert read(i,'walk_error')==read(i,'walk_missed')==b'\0'
    if socket_mode:
        assert lib.counts['tls_tickets']==2 and lib.counts['received_datagrams']>0
        if socket_mode=='direct':assert lib.counts['direct_offers']==2 and lib.counts['peer_datagrams']>0
    report=dict(passed=True,delayed_peer_waiting_card=True,shared_character_select=True,selection_frames=selection_frames,ready_masks=sorted(lobby_ready_masks),zero_scanout_misses=True,matched_steps=matched*64,confirmed_checkpoints=matched,repairs=repairs,lost_reply_recovered=dropped,escaped_notification=burst,
                slow_peer_fields=90,fatality_and_rematch=True,disconnect_returns_title=True,stack=stack,hardware_tested=False,backend=('real AVR / ESP endpoint / local mutual-TLS Room / UDP '+socket_mode) if socket_mode else 'real ESP endpoint / in-process peers',socket_counts=lib.counts if socket_mode else None,
                rom_sha256=hashlib.sha256((O/'MORTALK1.UZE').read_bytes()).hexdigest())
    report_path.write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))
finally:
    for a in apis:
        try:a.command('QUIT');a.close()
        except Exception:pass
    for p in processes:
        try:p.wait(timeout=3)
        except subprocess.TimeoutExpired:p.terminate();p.wait(timeout=3)
    for log in logs:log.close()
    for i in range(2):(D/str(i)/'MORTALK1.UZE').unlink(missing_ok=True)
    if socket_mode:lib.close()
