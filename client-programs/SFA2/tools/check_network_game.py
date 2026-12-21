"""Two actual AVR game instances + real ESP endpoint, timed UART/PA7 fixture.

The backend is an in-process link, not Wi-Fi. Separate firmware socket tests
exercise TLS matchmaking, UDP relay and direct peers.
"""
import collections,ctypes as C,hashlib,json,os,socket,subprocess,time,zlib,struct
from pathlib import Path
from emulator_api import Api
R=Path(__file__).resolve().parents[1]
rollback=os.environ.get('SFA2_TEST_ROLLBACK')=='1'
worst=os.environ.get('SFA2_NET_TEST_WORST')=='1'
O=Path(os.environ.get('SFA2_NET_TEST_OUT',R/('build/rollback' if rollback else 'build/audio-fifo')))
quit_test=os.environ.get('SFA2_NET_TEST_END')=='1'
D=O/('rollback-worst' if worst else 'rollback-quit' if rollback and quit_test else 'rollback' if rollback else 'play-quit' if quit_test else 'play')
D.mkdir(parents=True,exist_ok=True)
N=Path(os.environ.get('UZENET_FIRMWARE',R.parents[2]/'uzenet-master/custom-firmware'))
target_steps=900 if quit_test or worst else 1200
sym={p[-1]:int(p[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
flash=(O/'SFA2-walk.bin').read_bytes()
table_size=next(int(p[1],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(p:=l.split())==4 and p[-1]=='net_state')
ranges=[struct.unpack_from('<HB',flash,sym['net_state']+i) for i in range(0,table_size,3)]
def crc(data):
    v=0
    for b in data:
        v^=b
        for _ in range(8):v=((v<<1)^(7 if v&128 else 0))&255
    return v
def record(kind,payload):
    data=bytes([kind])+bytes(payload);data+=bytes([crc(data)])
    return bytes([126])+b''.join(bytes([125,b^32]) if b in (125,126) else bytes([b]) for b in data)+bytes([126])
libfile=D/'peer.so'
subprocess.run(['cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-fPIC','-shared',
    *(['-DSFA2_TEST_ROLLBACK=1'] if rollback else []),
    *(['-DSFA2_TEST_WORST=1'] if worst else []),
    '-I'+str(N/'include'),*[str(N/'src'/('un_'+n+'.c')) for n in ('wire','endpoint','services','game','client','direct','relay','pace','oob')],
    str(N/'tests/relay_crypto.c'),str(R/'tools/network_peer_fixture.c'),'-lcrypto','-o',str(libfile)],check=True)
lib=C.CDLL(str(libfile));lib.fixture_reset()
apis=[];processes=[];logs=[];seen=[{},{}];steps=[0,0];ack=[0,0];entered=[False,False];rx_count=[0,0]
now=0;packets=[0,0];menus=[set(),set()];minima=[];snapshots=0;dropped=False;paused_burst=False
corrupted=False;corruption_armed=False;desync_seen=[False,False];name_cards=[False,False]
slow_until=0;quit_done=[False,False]
lost_burst=lost_burst_ack=False
sync_widths=collections.Counter();sync_intervals=collections.Counter()
def read(i,n,k=1):return apis[i].memory('SRAM',sym[n],k)
def put(i,n,v):apis[i].command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v)))
def probe(i,cmd=''):
    v=apis[i].command('NET_PROBE '+cmd);assert not v['overrun'],(i,v)
    for b in v['tx']:lib.fixture_byte(i,b,now)
    rx_count[i]=v['received'];return v
def physical(i,f):
    if corrupted:return 0
    if quit_test and f>=target_steps:
        if i:return 0
        return {1:8,3:32,5:8}.get((f-target_steps)%16,0)
    # P1 chooses Ken, then P2 moves two rows and chooses Zangief.
    if i==0 and f==10:return 128
    if i==0 and f==20:return 8
    if i==1 and f==30:return 32
    if i==1 and f==50:return 8
    if f<820:return 0
    # Held inputs can remain correct despite missing packets. Alternate every
    # tick around the deliberate silence so its first prediction is wrong.
    if worst and 845<=f<880:return 1024 if f&1 else 0
    t=f%120
    if t<30:return 128 if i==0 else 64
    if t<38:return 16|1024
    if t<55:return 32|2048
    if t<58:return 32
    if t<61:return 160 if i==0 else 96
    if t<68:return (128 if i==0 else 64)|1024
    return (2 if i==0 else 1) if t<90 else 0
def snap(i):
    global snapshots
    f=lib.fixture_frame(i);menus[i].add(read(i,'game_menu')[0])
    if rollback:
        steps[i]+=1;snapshots=min(steps)
        if not steps[i]%100:
            print('Rollback progress',i,steps[i],'repairs',lib.fixture_repairs(i),
                  'audio',read(i,'audio_music_underruns').hex(),read(i,'audio_sfx_underruns',2).hex(),flush=True)
        return
    if f%64==63:
        ram=apis[i].memory('SRAM',0,4096)
        canonical=bytes(ram[(p+j)&4095] for p,n in ranges for j in range(n))
        lib.fixture_expect(i,f,zlib.crc32(canonical))
    fields=[('game',145),('game_prefight',2),('game_seconds',1),('game_menu',1),
            ('game_player',1),('game_opponent',1),('game_pause',1),('game_select_slot',1),
            ('game_net_hold',1),('sequence_move',2),('sequence_age_high',2),
            ('super_frame',10),('presentation_mode',1)]
    values={name:read(i,name,n).hex() for name,n in fields}
    steps[i]+=1
    if not corrupted:seen[i][f]=values
    if not corrupted and f in seen[i^1]:
        other=seen[i^1].pop(f);current=seen[i].pop(f)
        assert current==other,('game desync',f,i,{k:(current[k],other[k]) for k in current if current[k]!=other[k]})
        snapshots+=1
        if snapshots%100==0:print('Matched game steps:',snapshots,'menu:',current['game_menu'],flush=True)
    assert steps[i]==f+1,('duplicate/missing game step',i,steps[i],f,
        read(i,'network',3).hex(),read(i,'un_uart',42).hex(),values)
def arm(a):
    a.command(f'BREAK SET {sym["network_step_done"]//2}')
    a.command(f'BREAK SET {sym["network_names_ready"]//2}')
    if corruption_armed and a is apis[0]:a.command(f'BREAK SET {sym["GameNetworkState"]//2}')
def card(i):
    expected=bytearray(640)
    font=flash[sym['error_font']:sym['error_font']+180]
    for y,name in [(0,'LEE WEBER 12345678901234'[:20]),(16,'PLAYER TWO')]:
        x=(160-len(name)*6)//2
        for ch in name:
            for dx in range(5):
                glyph=ord(ch)-65 if 'A'<=ch<='Z' else 26+ord(ch)-48 if '0'<=ch<='9' else None
                bits=font[glyph*5+dx] if glyph is not None else 0
                for dy in range(7):
                    if bits&(1<<dy):expected[(y+dy)*20+(x+dx)//8]|=128>>((x+dx)&7)
            x+=6
    assert read(i,'bounds',640)==expected,('name card',i)
    name_cards[i]=True
try:
    for i in range(2):
        folder=D/str(i);folder.mkdir(exist_ok=True)
        rom=folder/'SFA2.uze'
        # Explicit private copy: keep the SD directory small for the emulator.
        __import__('shutil').copy2(O/'SFA2.uze',rom)
        launch=rom
        with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
        (folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\nAudioMasterVolume=0\n')
        log=(folder/'emulator.log').open('w');logs.append(log)
        p=subprocess.Popen([str(O/'cuzebox-net'),str(launch)],cwd=folder,
            env={**os.environ,'SDL_VIDEODRIVER':'offscreen','SDL_AUDIODRIVER':'dummy'},stdout=log,stderr=log);processes.append(p)
        for _ in range(150):
            try:a=Api(port,False);break
            except OSError:
                assert p.poll() is None
                time.sleep(.1)
        else:raise RuntimeError('emulator startup')
        apis.append(a);a.combat_boot(sym)
        a.command(f'RUN_TO {sym["walk_presented"]//2}')
        # Initial SD-to-SPI loading is much slower than a combat step in the
        # instruction emulator, especially while other test instances run.
        # This is a host wall-clock allowance, not a simulated frame budget.
        try:a.wait(180)
        except TimeoutError:
            a.command('PAUSE')
            print('Boot timeout',a.command('READ_REGS'),
                  {n:list(read(i,n)) for n in ('walk_error','walk_ready')},flush=True)
            raise
        put(i,'game_campaign',[1]);put(i,'game_menu',[2]);put(i,'game_title_choice',[2])
        a.command('SET_INPUT 0 8 10');a.command('STEP_INTO');a.command(f'RUN_TO {sym["NetworkJoin"]//2}');a.wait()
        probe(i,'ON');a.command('STACK_PROBE CLEAR')
        # Different dormant offline state must not poison session checksums.
        if i==0:
            put(i,'super_combat',[0x55]*62);put(i,'command_motion',[0x71]*12)
        arm(a)
        a.command('SET_INPUT 0 0 10');a.command('STEP_INTO')
    for field in range(7500):
        now+=17
        for i,a in enumerate(apis):
            if i==1 and name_cards[1]:
                if not slow_until:slow_until=field+90
                if field<slow_until:continue
            a.command(f'SET_INPUT 0 {physical(i,steps[i])} 10')
            sample=i==0 and field%31==0
            if sample:
                a.command('LOGIC_TRACE MASK 4');a.command('LOGIC_TRACE ENABLE');a.command('LOGIC_TRACE CLEAR')
            a.frames(1)
            if sample:
                st=a.command('LOGIC_TRACE STATUS');seq=st['first_seq'];events=[]
                while seq<st['first_seq']+st['count']:
                    page=a.command(f'LOGIC_TRACE READ {seq} 256');seq=page['next_seq'];events+=page['events']
                if len(events)>4:
                    falls=[e['abs_cycle'] for e in events if e['value']==0]
                    sync_intervals.update((y-x)&0xffffffff for x,y in zip(falls,falls[1:]))
                    sync_widths.update((y['abs_cycle']-x['abs_cycle'])&0xffffffff for x,y in zip(events,events[1:]) if x['value']==0 and y['value']==1)
                a.command('LOGIC_TRACE DISABLE')
            # Classic AVR has a 15-bit word PC. CUzeBox's raw API counter can
            # retain high bits after a backward relaxed RCALL, although its
            # instruction fetch and breakpoints use the masked address.
            pc=a.command('READ_REGS')['pc']&0x7fff
            if i==0 and corruption_armed and pc==sym['GameNetworkState']//2:
                # Corrupt after SETTLE/repair, immediately before the checksum.
                # A write between ticks may be legitimately undone by rollback.
                put(0,'game_seconds',[(read(0,'game_seconds')[0]-7)&255])
                corrupted=True;corruption_armed=False
                a.command('BREAK CLEAR ALL');a.command('STEP_INTO');a.wait();arm(a)
            if pc==sym['network_names_ready']//2:
                card(i);a.command('BREAK CLEAR ALL');a.command('STEP_INTO');a.wait()
                a.frames(3);a.screenshot(D/f'player-names-{i}.png');arm(a)
            if pc==sym['network_step_done']//2:
                snap(i)
                # A permanent breakpoint remains armed when single stepping.
                # Clear it while executing the checkpoint instruction.
                a.command('BREAK CLEAR ALL');a.command('STEP_INTO');a.wait()
                assert a.command('READ_REGS')['pc']&0x7fff!=sym['network_step_done']//2
                arm(a)
            v=probe(i)
            phase=read(i,'un_uart',42)[34]
            if phase==3 and not ack[i]:
                probe(i,'ACK 1');ack[i]=field+3
            if ack[i] and field>=ack[i] and not entered[i]:
                probe(i,'ACK 0')
                probe(i,'RX '+' '.join(map(str,record(0x80,[85,78,4,2,255,1,0,13,12,40]))))
                entered[i]=True
            state=read(i,'network',3)
            if quit_test and snapshots>=target_steps and state[0]==0 and read(i,'game_menu')[0]==2:quit_done[i]=True
            if corrupted and state[2]==6:desync_seen[i]=True
            else:
                # NetworkClose deliberately aborts the transport, then holds
                # ESP reset for two video fields before publishing UMP_OFF.
                closing=quit_test and state[0] in (0,5) and read(i,'game_menu')[0]==2
                assert phase!=7 or closing,('client transport fault',i,field,state.hex())
                assert state[0]!=6,('client policy fault',i,field,state.hex())
        lib.fixture_poll(now)
        for i in range(2):
            data=[]
            while True:
                b=lib.fixture_take(i)
                if b<0:break
                data.append(b)
            if data:
                packets[i]+=1
                # Lose one reply, forcing the actual AVR's timer/retry path.
                if i==0 and steps[0]==100 and not dropped:dropped=True;continue
                # Lose each side of a replay transaction once. Cached replies
                # must neither skip corrected inputs nor acknowledge twice.
                if rollback and lib.fixture_opcode(i)==36 and not lost_burst:
                    lost_burst=True;continue
                if rollback and lib.fixture_opcode(i)==37 and not lost_burst_ack:
                    lost_burst_ack=True;continue
                probe(i,'RX '+' '.join(map(str,data)))
        # A maximum escaped notification is ignored by the simple client,
        # but must survive its small RX ring and PA7's full modeled tail.
        if min(steps)>65 and not paused_burst:
            probe(0,'RX '+' '.join(map(str,record(0xb0,[125]*24))));paused_burst=True
        if snapshots>=target_steps and not corrupted and not corruption_armed and not quit_test:
            corruption_armed=True;arm(apis[0])
        if all(quit_done) if quit_test else all(desync_seen):break
        if field%200==0:print('Video fields',field,'steps',steps,'handshakes',entered,flush=True)
    assert snapshots>=target_steps and dropped and paused_burst,(steps,snapshots,dropped,menus)
    assert all({0,1,3}<=m for m in menus),menus
    assert all(name_cards) and (all(quit_done) if quit_test else all(desync_seen)) and lib.fixture_forced_wait(),(
        name_cards,desync_seen,lib.fixture_forced_wait(),[read(i,'network',3).hex() for i in range(2)])
    if not quit_test:assert all(lib.fixture_desync(i) for i in range(2))
    else:
        assert all(lib.fixture_ends(i)==1 and lib.fixture_end_status(i,now)==9 for i in range(2))
    assert min(lib.fixture_barriers(i) for i in range(2))>=2
    assert max(lib.fixture_barrier_waits(i) for i in range(2))>=60
    assert [lib.fixture_delay(i) for i in range(2)]==[3,3]
    assert min(lib.fixture_checks(i) for i in range(2))>=target_steps//64
    assert min(lib.fixture_names(i) for i in range(2))>=2
    if rollback:
        assert sum(lib.fixture_repairs(i) for i in range(2))>0
        assert lost_burst and lost_burst_ack
        if worst:assert max(lib.fixture_largest_burst(i) for i in range(2))==4
        assert all(lib.fixture_burst_acks(i)==lib.fixture_repairs(i) for i in range(2))
    for i,a in enumerate(apis):
        v=a.command('STACK_PROBE');v['stack_bytes']=0x10ff-v['minimum_sp'];v['gap_bytes']=v['minimum_sp']+1-(sym['__bss_end']&65535)
        assert v['gap_bytes']>=32,v
        assert read(i,'audio_music_underruns')==b'\0' and read(i,'audio_sfx_underruns',2)==b'\0\0',(
            i,read(i,'audio_music_underruns').hex(),read(i,'audio_sfx_underruns',2).hex(),v)
        minima.append(v)
        # Error display (180 fields), bounded CANCEL (210), then the two-field
        # hardware-reset fallback. The old reset-only client needed just 210.
        a.command('BREAK CLEAR ALL');a.command('SET_INPUT 0 0 440');a.frames(420)
        assert read(i,'network')[0]==0 and read(i,'game_net_hold')[0]==0,(i,read(i,'network',3).hex(),a.command('READ_REGS'))
    print("SYNC",sync_intervals,sync_widths,flush=True)
    assert set(sync_intervals)=={910,1820} and set(sync_widths)=={68,136,774}
    report=dict(passed=True,sync_intervals=dict(sync_intervals),sync_widths=dict(sync_widths),matched_game_steps=0 if rollback else snapshots,steps=steps,fields=field,uart_packets=packets,
        rollback=rollback,repair_counts=[lib.fixture_repairs(i) for i in range(2)],
        replay_records=[lib.fixture_replay_records(i) for i in range(2)],
        largest_burst=[lib.fixture_largest_burst(i) for i in range(2)],
        burst_acknowledgements=[lib.fixture_burst_acks(i) for i in range(2)],
        lost_burst_recovered=lost_burst,lost_burst_ack_recovered=lost_burst_ack,
        received_bytes=rx_count,full_pause_tail_bytes=13,receive_hardware_slots=2,
        lost_reply_recovered=dropped,escaped_notification=paused_burst,menus=[sorted(m) for m in menus],
        disconnect_passed=True,stack=minima,hardware_tested=False,backend='real ESP endpoint / in-process peer transport',
        automatic_delay=[lib.fixture_delay(i) for i in range(2)],
        checksum_submissions=[lib.fixture_checks(i) for i in range(2)],
        saved_name_queries=[lib.fixture_names(i) for i in range(2)],
        player_name_cards=name_cards,desync_detected=desync_seen,checksum_wait_recovered=True,
        desync_injection='settled checksum boundary' if not quit_test else None,
        barrier_submissions=[lib.fixture_barriers(i) for i in range(2)],
        barrier_wait_polls=[lib.fixture_barrier_waits(i) for i in range(2)],slow_loader_fields=90,
        agreed_quit=quit_test,quit_submissions=[lib.fixture_ends(i) for i in range(2)],
        checksum_bytes=sum(n for p,n in ranges),
        debug_only=False,bootloader_fit=(len(flash)<=61440),
        code_sha256=hashlib.sha256(flash).hexdigest(),
        asset_container_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest())
    (O/('network-worst-case-checks.json' if worst else 'network-session-checks.json' if quit_test else 'network-game-checks.json')).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
finally:
    for a in apis:
        try:a.command('QUIT');a.close()
        except Exception:pass
    for p in processes:
        try:p.wait(timeout=3)
        except subprocess.TimeoutExpired:p.terminate();p.wait(timeout=3)
    for log in logs:log.close()
