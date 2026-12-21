"""Two UMK3NET consoles, the real ESP endpoint and the timed UART/PA7 probe.

Adapted from SFA2/tools/check_network_game.py and MortalKombat's version.
The backend is an in-process link, not Wi-Fi; it checks the AVR side:
matchmaking wait, shared selection, lockstep steps, state CHECKs, a lost
reply, an escaped notification burst, a slow peer, a rematch through
selection, an injected desync (both return to the title) and the stack.
Needs the CUzeBox build with NET_PROBE (SFA2's network-stack emulator).
"""
import ctypes as C,hashlib,json,os,random,socket,struct,subprocess,time
from pathlib import Path
from emulator_api import Api
R=Path(__file__).resolve().parents[1];O=R/'build/net';D=O/'check';D.mkdir(parents=True,exist_ok=True)
N=Path(os.environ.get('UZENET_FIRMWARE',R.parents[2]/'uzenet-main-mk-20261218/custom-firmware'))
EMU=Path(os.environ.get('MK_NET_EMULATOR',R.parent/'SFA2/build/network-stack/emulator/cuzebox'))
ROM=Path(os.environ.get('MK_NET_ROM',O/'UMK3NET.UZE'))
# A private executable copy, as SFA2's check keeps (cuzebox-net).
local=D/'cuzebox-net';__import__('shutil').copy2(EMU,local);local.chmod(0o755);EMU=local
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
sizes={p[-1]:int(p[1],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split())==4}
flash=(O/'MK.bin').read_bytes()
assert ROM.read_bytes()[512:512+len(flash)]==flash,'ROM and linked symbols differ; rebuild with tools/build.py --network'
table=next(n for n in sym if n.startswith('network_state'))
ranges=[struct.unpack_from('<HB',flash,sym[table]+k) for k in range(0,sizes[table],3)]
def record(kind,payload):
    data=bytes([kind])+bytes(payload);v=0
    for b in data:
        v^=b
        for _ in range(8):v=((v<<1)^(7 if v&128 else 0))&255
    return bytes([126])+b''.join(bytes([125,b^32]) if b in (125,126) else bytes([b]) for b in data+bytes([v]))+bytes([126])
subprocess.run(['cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-fPIC','-shared','-I'+str(N/'include'),
    *[str(N/'src'/('un_'+n+'.c')) for n in ('wire','endpoint','services','game','client','direct','relay','pace','oob')],
    str(N/'tests/relay_crypto.c'),str(R/'tools/network_peer_fixture.c'),'-lcrypto','-o',str(D/'peer.so')],check=True)
def state_hash(data):
    """network.inc GameNetworkState: two running 16-bit sums."""
    a=b=0
    for c in data:a=(a+c)&65535;b=(b+a)&65535
    return b<<16|a

lib=C.CDLL(str(D/'peer.so'));lib.fixture_reset();lib.fixture_last_hash.restype=C.c_uint32
# Compared after every agreed step: everything the CHECK covers and more.
fields={'mk_x':4,'position_fraction':2,'mk_damage':4,'mk_action':2,'mk_reaction':2,'mk_action_tick':2,'mk_stance':2,
 'mk_native_jump':2,'mk_fighter':2,'mk_round_state':1,'mk_round_tick':2,'mk_round_wins':2,'mk_timer':1,'mk_game_ticks':2,
 'mk_camera':4,'mk_stage':1,'mk_projectile':2,'mk_projectile_x':4,'mk_clone':24,'mk_stamina':2,'mk_input_raw':4,
 'motion_history':4,'mk_match_done':1,'mk_hits':4,'mk_blocks':4,'mk_net_step':2}
apis=[];processes=[];logs=[];seen=[{},{}];steps=[0,0];ack=[0,0];entered=[False,False]
matches=[[],[]];was_playing=[False,False]
now=0;matched=0;dropped=burst=False;stack=[];selections=[[],[]];checked=[0,0];pending=[{},{}]
corrupt_at=None;corrupted=False;match_steps=None;returned=[False,False];match_ends=[0,0];slow_until=None;waited=False
rng=[random.Random(f'umk3net {i}') for i in range(2)];held=[0,0]
def read(i,n,k=1):return apis[i].memory('SRAM',sym[n],k)
def num(i,n,k=1):return int.from_bytes(read(i,n,k),'little')
def put(i,n,v):apis[i].command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v)))
def probe(i,cmd=''):
    v=apis[i].command('NET_PROBE '+cmd);assert not v['overrun'],(i,now,v)
    for b in v['tx']:lib.fixture_byte(i,b,now)
    return v
def arm(a):
    for label in ('mk_simulated','mk_front_ready'):a.command(f'BREAK SET {sym[label]//2}')
    if corrupt_at is not None and not corrupted and a is apis[0]:a.command(f'BREAK SET {sym["mk_network_hash"]//2}')
def resume(a):
    a.command('BREAK CLEAR ALL');a.command('STEP_INTO');a.wait();arm(a)
def select_input(i,t):
    """P1 (console 0) moves left once, wrapping to Stryker, and takes him; P2
    moves down (Cyrax) and takes it."""
    state=num(i,'mk_front_state')
    if i==0 and state==2:return {6:64,14:256}.get(t%24,0)
    if i==1 and state==3:return {6:32,14:256}.get(t%24,0)
    return 0
def fight_input(i):
    if rng[i].random()<.08:held[i]=rng[i].choice([0,64,128,32,16,1,2,256,512,1024,2048,32|256,64|1,128|2,16|128])
    return held[i]
def begin(i,a):
    a.command('SET_INPUT 0 8 6');a.command(f'RUN_TO {sym["mk_network_begin"]//2}');a.wait()
    probe(i,'ON');a.command('STACK_PROBE CLEAR');a.command('SET_INPUT 0 0 4');arm(a);a.command('STEP_INTO')
try:
    for i in range(2):
        folder=D/str(i);folder.mkdir(exist_ok=True);rom=folder/'UMK3NET.UZE';rom.unlink(missing_ok=True)
        __import__('shutil').copy2(ROM,rom)
        with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
        (folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\nAudioMasterVolume=0\n')
        log=(folder/'emulator.log').open('w');logs.append(log)
        p=subprocess.Popen([str(EMU),str(rom)],cwd=folder,env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'},stdout=log,stderr=log);processes.append(p)
        for _ in range(150):
            try:a=Api(port,False);break
            except OSError:assert p.poll() is None;time.sleep(.1)
        else:raise RuntimeError('emulator startup')
        apis.append(a);a.command(f'RUN_TO {sym["mk_title_ready"]//2}');a.wait()
    begin(0,apis[0])
    front=[0,0]
    for field in range(20000):
        now+=17
        for i,a in enumerate(apis):
            if i==1:
                # Console 1 joins two seconds later: console 0 waits on the title.
                if field<120:continue
                if field==120:
                    assert num(0,'mk_net_phase')==2 and num(0,'mk_front_state')==1 and not num(0,'mk_net_failed')
                    waited=True;begin(1,a)
                # Then stall console 1 for 90 fields in the middle of a fight.
                if slow_until and field<slow_until:continue
            if returned[i]:a.command('SET_INPUT 0 0 4');a.frames(1);continue
            playing=num(i,'mk_front_state')==4
            if playing and not was_playing[i]:matches[i].append(list(read(i,'mk_fighter',2)))
            was_playing[i]=playing
            buttons=fight_input(i) if playing else select_input(i,front[i])
            front[i]+=not playing
            a.command(f'SET_INPUT 0 {buttons} 10');a.frames(1)
            pc=a.command('READ_REGS')['pc']&0x7fff
            if pc==sym['mk_front_ready']//2:
                selections[i].append(steps[i]);resume(a)
            elif corrupt_at is not None and not corrupted and i==0 and pc==sym['mk_network_hash']//2:
                put(0,'mk_timer',[(num(0,'mk_timer')+7)&255]);corrupted=True;resume(a)
            elif pc==sym['mk_simulated']//2:
                ram=a.memory('SRAM',0,4096);ram+=ram
                assert not ram[sym['walk_error']&4095],('loading/error raster during play',i,steps[i])
                values={n:ram[sym[n]&4095:(sym[n]&4095)+k].hex() for n,k in fields.items()}
                f=steps[i];steps[i]+=1
                if not int(values['mk_net_step'],16) or not (int.from_bytes(bytes.fromhex(values['mk_net_step']),'little')&63):
                    pending[i][int.from_bytes(bytes.fromhex(values['mk_net_step']),'little')]=state_hash(bytes(ram[(p_+j)&4095] for p_,n in ranges for j in range(n)))
                if not corrupted:
                    seen[i][f]=values
                    if f in seen[i^1]:
                        other=seen[i^1].pop(f);current=seen[i].pop(f)
                        assert current==other,('desync',f,{k:(current[k],other[k]) for k in current if current[k]!=other[k]})
                        matched+=1
                        if matched%200==0:print('matched steps',matched,'timer',current['mk_timer'],flush=True)
                # End the first match identically on both consoles at step 700:
                # P1 has one round, P2's health is gone.
                if f==700:
                    put(i,'mk_round_wins',[1,0]);put(i,'mk_damage',[0,0,100,0])
                if values['mk_match_done']!='00' and match_ends[i]<len(selections[i]):match_ends[i]=len(selections[i])
                resume(a)
            if lib.fixture_checks(i)>checked[i]:
                checked[i]=lib.fixture_checks(i)
                if not corrupted:
                    assert lib.fixture_last_hash(i) in pending[i].values(),('state hash',i,hex(lib.fixture_last_hash(i)),{k:hex(v) for k,v in pending[i].items()})
            probe(i)
            phase=read(i,'un_uart',42)[34]
            if phase==3 and not ack[i]:probe(i,'ACK 1');ack[i]=field+3
            if ack[i] and field>=ack[i] and not entered[i]:
                probe(i,'ACK 0');probe(i,'RX '+' '.join(map(str,record(0x80,[85,78,4,2,255,1,0,13,12,40]))));entered[i]=True
            if corrupted:
                if num(i,'mk_front_state')==1 and num(i,'mk_net_phase')==0:returned[i]=True
            else:assert phase!=7 and not num(i,'mk_net_failed'),('network fault',i,field,phase,num(i,'mk_net_phase'))
        lib.fixture_poll(now)
        for i in range(2):
            data=[]
            while (b:=lib.fixture_take(i))>=0:data.append(b)
            if data:
                # Lose one reply: the AVR's retry timer must recover it.
                if i==0 and steps[0]>=100 and not dropped:dropped=True;continue
                probe(i,'RX '+' '.join(map(str,data)))
        # An escaped maximum notification must survive the 32-byte ring and PA7.
        if min(steps)>65 and not burst:probe(0,'RX '+' '.join(map(str,record(0xb0,[125]*24))));burst=True
        if min(steps)>300 and slow_until is None:slow_until=field+90
        # Second match running: arm the desync after 300 more agreed steps.
        if all(len(s)>=2 for s in selections):
            if match_steps is None:match_steps=min(steps)
            elif corrupt_at is None and min(steps)>=match_steps+300:corrupt_at=field;arm(apis[0])
        if all(returned):break
        if field%500==0:print('fields',field,'steps',steps,'selections',selections,'checks',checked,flush=True)
        if corrupted and field%250==0:
            for i in range(2):
                pc=apis[i].command('READ_REGS')['pc']&0x7fff;fn=max((v,n) for n,v in sym.items() if v<=pc*2 and v<0x10000)
                print('after desync',i,fn[1],hex(pc*2-fn[0]),{n:num(i,n) for n in ('mk_front_state','mk_net_failed','mk_net_phase','walk_error','mk_match_done')},'uart',read(i,'un_uart',42)[34],flush=True)
    print('done at field',field,'steps',steps,flush=True)
    assert waited and all(entered) and dropped and burst and slow_until
    assert [len(s) for s in selections]==[2,2] and selections[0]==selections[1],selections
    assert matches[0]==matches[1] and matches[0][0]==[8,4],('both consoles play Smoke against Cyrax first',matches)
    assert all(match_ends),('first match did not end',match_ends)
    assert matched>=1000,(matched,steps)
    assert corrupted and all(returned),('desync did not return both consoles to the title',returned,[num(i,'mk_net_phase') for i in range(2)])
    assert all(lib.fixture_desync(i) for i in range(2)),[lib.fixture_desync(i) for i in range(2)]
    assert lib.fixture_forced_wait() and min(checked)>=matched//64-1,(lib.fixture_forced_wait(),checked)
    delay=[lib.fixture_delay(i) for i in range(2)]
    for i,a in enumerate(apis):
        # The ROM checks the ESP's seat reply (1 or 2) but keeps no copy:
        # the grants carry both seats' pads, so nothing reads it.
        assert num(i,'walk_missed')==0,(i,num(i,'walk_missed'))
        v=a.command('STACK_PROBE');v['stack_bytes']=0x10ff-v['minimum_sp'];v['gap_bytes']=v['minimum_sp']+1-(sym['__bss_end']&65535)
        assert v['gap_bytes']>=16,v
        stack.append(v)
    report=dict(passed=True,waiting_on_title=True,shared_selection=True,fighters=list(read(0,'mk_fighter',2)),matches=matches,selection_steps=selections,
        matched_steps=matched,steps=steps,crc_checks=checked,forced_check_wait=True,lost_reply_recovered=dropped,escaped_notification=burst,
        slow_peer_fields=90,rematch_through_selection=True,desync_detected=[bool(lib.fixture_desync(i)) for i in range(2)],
        desync_returns_title=True,automatic_delay=delay,zero_scanout_misses=True,stack=stack,hardware_tested=False,
        backend='real ESP endpoint / in-process peers',rom_sha256=hashlib.sha256(ROM.read_bytes()).hexdigest())
    (O/'network-game-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
finally:
    for a in apis:
        try:a.command('QUIT');a.close()
        except Exception:pass
    for p in processes:
        try:p.wait(timeout=3)
        except subprocess.TimeoutExpired:p.terminate();p.wait(timeout=3)
    for log in logs:log.close()
