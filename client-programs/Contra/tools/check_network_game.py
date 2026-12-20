"""Run two shipping AVR ROMs through the real ESP lockstep endpoint.

Only the TLS/peer transport is in process. UART baud, two hardware receive
slots, escaping, and PA7's 13-byte pause tail run in the instruction emulator.
"""
import bisect,collections,ctypes as C,hashlib,json,os,shutil,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
from gameplay_types import Game
R=Path(__file__).resolve().parents[1];O=R/'build/jungle'
emulator=Path(os.environ.get('CONTRA_NET_EMULATOR',str(O/'emulator-net/cuzebox')))
# 1: enter through the shipping file's launcher instead of the level program.
from_launcher=os.environ.get('CONTRA_NET_LAUNCHER')=='1'
image=R/('default/CONTRA.UZE' if from_launcher else 'build/jungle/direct/CONTRA.UZE')
draw_trace=os.environ.get('CONTRA_DRAW_TRACE')=='1'
negative=os.environ.get('CONTRA_NET_CORRUPT')=='1'
run_name=os.environ.get('CONTRA_NET_RUN',('network-negative' if negative else 'network-check'))
assert run_name.replace('-','').isalnum()
D=O/run_name;D.mkdir(exist_ok=True)
N=Path(os.environ.get('UZENET_FIRMWARE','/home/datastream/dev/uzenet-main/custom-firmware'))
sym={p[-1]:int(p[0],16) for l in (O/'CONTRA.sym').read_text().splitlines() if len(p:=l.split())==3}
def record(kind,payload):
    data=bytes([kind])+bytes(payload);v=0
    for b in data:
        v^=b
        for _ in range(8):v=((v<<1)^(7 if v&128 else 0))&255
    data+=bytes([v])
    return bytes([126])+b''.join(bytes([125,b^32]) if b in (125,126) else bytes([b]) for b in data)+bytes([126])
def state_hash(data):
    a=1;b=0
    for value in data:a=(a+value)&65535;b=(b+a)&65535
    return (b<<16)|a
libfile=D/'peer.so'
subprocess.run(['cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-fPIC','-shared','-I'+str(N/'include'),
    *[str(N/'src'/('un_'+n+'.c')) for n in ('wire','endpoint','services','game','client','direct','relay','pace','oob')],
    str(N/'tests/relay_crypto.c'),str(R/'tools/network_peer_fixture.c'),'-lcrypto','-o',str(libfile)],check=True)
lib=C.CDLL(str(libfile));lib.fixture_reset()
apis=[];procs=[];logs=[];seen=[{},{}];steps=[0,0];matched=0;acks=[0,0];entered=[False,False]
raw=[bytearray(),bytearray()];dropped=False;burst=False;now=0;minima=[];syncs=collections.Counter()
steady=[{},{}];timing=[]
inputs=[[],[]];progress=[[],[]]
corrupted=False
profile_start=int(os.environ.get('CONTRA_PROFILE_START','0'));profile_end=int(os.environ.get('CONTRA_PROFILE_END','0'))
profile_active=False;profile_done=False;late_events=[];last_late=-1;min_stream_lead=[255,255];stream_underflows=[]
reference=C.CDLL(str(O/'coop-host.so'));reference.JungleGameTickPair.argtypes=[C.c_uint8,C.c_uint8]
reference.JungleGameStart(2);reference_game=Game.in_dll(reference,'jungle_game');reference_game.rng=0
route_file=Path(os.environ.get('CONTRA_NET_ROUTE',str(O/'jungle-coop-route.json'))).resolve()
route=json.loads(route_file.read_text())
target=int(os.environ.get('CONTRA_NET_STEPS','800'))
require_clear=os.environ.get('CONTRA_NET_REQUIRE_CLEAR',str(int(target>=len(route)+120)))=='1'
report_name=os.environ.get('CONTRA_NET_REPORT','network-desync-checks.json' if negative else 'network-game-checks.json')
assert Path(report_name).name==report_name and report_name.endswith('.json')
def read(i,n,k=1):return apis[i].memory('SRAM',sym[n],k)
def pad(i,nes):
    uz=sum(v for bit,v in enumerate((128,64,32,16,8,4,1,256)) if nes&(1<<bit))
    apis[i].command(f'SET_INPUT 0 {uz} 65535')
def probe(i,cmd='',response=None):
    v=response if response is not None else apis[i].command('NET_PROBE '+cmd)
    assert not v['overrun'],('UART overrun',i,v,read(i,'un_uart',98).hex(),apis[i].command('READ_REGS'))
    for b in v['tx']:
        if entered[i]:lib.fixture_byte(i,b,now)
        elif b==0x37:apis[i].command('NET_PROBE RX 56')
        else:
            raw[i].append(b)
            if raw[i].endswith(b'+++') or raw[i].endswith(b'\r\n'):
                apis[i].command('NET_PROBE RX '+('62' if raw[i].endswith(b'AT+CIPSEND\r\n') else '79 75 13 10'))
    return v
def checkpoint(i):
    global matched,profile_active,profile_done,last_late,min_stream_lead
    state=read(i,'jungle_game',C.sizeof(Game));f=lib.fixture_frame(i)
    if f%64==63:lib.fixture_expect(i,f,state_hash(state))
    assert steps[i]==f,('skipped grant',i,steps[i],f)
    steps[i]+=1;seen[i][f]=state
    g=Game.from_buffer_copy(state);inputs[i].append([g.old_pad,g.old_pad2])
    column=read(i,'jungle_stream_column')[0];row=read(i,'jungle_stream_row')[0]
    lead=column-((g.camera+255)//32);min_stream_lead[i]=min(min_stream_lead[i],lead)
    if lead<1:stream_underflows.append(dict(peer=i,frame=f,column=column,row=row,camera=g.camera))

    if os.environ.get('CONTRA_REQUIRE_ZERO')=='1':
        late=int.from_bytes(read(i,'jungle_late_draws',2),'little')
        if late:
            (D/f'missed-peer-{i}-frame-{f}.bin').write_bytes(state)
            (D/f'missed-peer-{i}-frame-{f}-sram.bin').write_bytes(apis[i].memory('SRAM',0,4096))
            failure=dict(peer=i,step=f,late=late,camera=g.camera,
                counters={n:int.from_bytes(read(i,n,2),'little') for n in
                    ('jungle_fields','last_present','jungle_compose_fields','jungle_last_restore_bytes','jungle_last_restore_runs')},
                registers=apis[i].command('READ_REGS'),
                uze_sha256=hashlib.sha256(image.read_bytes()).hexdigest())
            (D/'deadline-failure.json').write_text(json.dumps(failure,indent=2)+'\n')
            if draw_trace:
                for peer in range(2):
                    apis[peer].command(f'LOGICAL EXPORT {D}/draw-trace-{peer}.jsonl')
            raise AssertionError(('drawing deadline missed',i,f,late,g.camera))
    if i==0 and profile_start:
        late=int.from_bytes(read(i,'jungle_late_draws',2),'little')
        if late!=last_late:
            entry=dict(step=f,late=late,camera=g.camera,objects=int.from_bytes(read(i,'jungle_object_count'),'little'),
                restored=int.from_bytes(read(i,'jungle_last_restore_bytes',2),'little'),runs=int.from_bytes(read(i,'jungle_last_restore_runs',2),'little'))
            late_events.append(entry);last_late=late;print('Late draw event',entry,flush=True)
        if not profile_active and not profile_done and f>=profile_start:
            apis[i].command('PROFILE CLEAR');apis[i].command('PROFILE ON');profile_active=True
        if profile_active and f>=profile_end:
            apis[i].command('PROFILE OFF');profile_active=False;profile_done=True
            labels=sorted((int(p[0],16)//2,p[-1]) for l in (O/'CONTRA.sym').read_text().splitlines() if len(p:=l.split())==3 and p[1] in ('t','T'))
            addresses=[a for a,n in labels];buckets=collections.Counter();hot=[]
            words=(O/'CONTRA.bin').stat().st_size//2
            for pc in range(0,words,48):
                for item in apis[i].command(f'READ_PROFILE {pc} {min(48,words-pc)}')['samples']:
                    if item['cycles']:
                        buckets[labels[bisect.bisect_right(addresses,item['pc'])-1][1]]+=item['cycles'];hot.append(item)
            report=dict(start=profile_start,end=f,cycles_by_label=buckets.most_common(),hot=sorted(hot,key=lambda v:-v['cycles'])[:80],late_events=late_events,
                uze_sha256=hashlib.sha256(image.read_bytes()).hexdigest())
            (O/'network-profile.json').write_text(json.dumps(report,indent=2)+'\n')

    if i==0 and not corrupted:
        reference.JungleGameTickPair(g.old_pad,g.old_pad2)
        if bytes(reference_game)!=state:
            (O/'network-host-expected.bin').write_bytes(bytes(reference_game));(O/'network-avr-actual.bin').write_bytes(state)
            (O/'network-inputs.json').write_text(json.dumps(inputs)+'\n')
            raise AssertionError(('AVR/host gameplay difference',f,[(k,a,b) for k,(a,b) in enumerate(zip(bytes(reference_game),state)) if a!=b]))
    if steps[i] in (30,60,90,200,400,600,1000,2000,3000):
        steady[i][steps[i]]={n:int.from_bytes(read(i,n,2),'little') for n in ('jungle_fields','jungle_presented','jungle_late_draws')}
    if not f%300:
        progress[i].append(dict(frame=f,camera=g.camera,players=[g.player.x,g.player2.x],deaths=g.deaths,boss=g.boss_phase))
        print('Game progress',i,progress[i][-1],flush=True)
    if 120<=f<140 and i==0:print('Route sample',f,[g.old_pad,g.old_pad2],route[f-120],flush=True)
    if f in seen[i^1] and not corrupted:
        other=seen[i^1].pop(f);actual=seen[i].pop(f)
        assert actual==other,('state diverged',f,[(k,a,b) for k,(a,b) in enumerate(zip(actual,other)) if a!=b])
        matched+=1
    apis[i].command('BREAK CLEAR ALL');apis[i].command('STEP_INTO');apis[i].wait()
    apis[i].command(f'BREAK SET {sym["NetworkStepDone"]//2}')
try:
    for i in range(2):
        folder=D/str(i);folder.mkdir(exist_ok=True);shutil.copy2(image,folder/'CONTRA.UZE')
        with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
        (folder/'config.cfg').write_text('RenderPath=3\nSpiRamPagesMode=3\nFrameRateLimiter=0\nResidentBootloader=1\n')
        log=(folder/'log.txt').open('w');logs.append(log)
        p=subprocess.Popen([str(emulator),'--headless','--paused','--unthrottled','--api-port',str(port),
            '--data-dir',str(folder/'user-data'),str(folder/'CONTRA.UZE')],cwd=folder,
            env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'},stdout=log,stderr=log);procs.append(p)
        for _ in range(200):
            try:a=Api(port);break
            except OSError:assert p.poll() is None;time.sleep(.1)
        else:raise TimeoutError('API startup')
        apis.append(a);a.command('LOAD_ROM WAIT '+str(folder/'CONTRA.UZE'));a.frames(900)
        if from_launcher:
            level=(O/'CONTRA.bin').read_bytes()
            pad(i,0);a.frames(12)
            for _ in range(2):pad(i,4);a.frames(6);pad(i,0);a.frames(6)
            a.screenshot(folder/'menu.png');pad(i,16);a.frames(6);pad(i,0)
            for _ in range(200):
                a.frames(5)
                if a.memory('FLASH',0,256)==level[:256] and a.memory('FLASH',len(level)-256,256)==level[-256:]:break
            else:raise TimeoutError('level was not flashed')
            a.command(f'BREAK SET {sym["NetworkJoin"]//2}');a.frames(400)
            assert read(i,'jungle_error')==b'\0'
        else:
            assert read(i,'jungle_error')==b'\0';a.screenshot(folder/'menu.png')
            # Select Uzenet through the physical menu, stopping before reset/bootstrap.
            pad(i,4);a.frames(12);pad(i,0);a.frames(12);pad(i,4);a.frames(12);pad(i,0);a.frames(12)
            a.command(f'BREAK SET {sym["NetworkJoin"]//2}');pad(i,16);a.frames(20)
        assert a.command('READ_REGS')['pc']&0x7fff==sym['NetworkJoin']//2,(a.command('READ_REGS'),read(i,'menu_choice'),read(i,'runtime_mode'))
        probe(i,'ON');a.command('STACK_PROBE CLEAR');a.command('BREAK CLEAR ALL');pad(i,0)
        a.command(f'BREAK SET {sym["NetworkStepDone"]//2}');a.command('STEP_INTO');a.wait()
        if draw_trace:
            # Passive observation at compositor completion. The unreachable
            # input PC never changes controller packets; controller 2 is
            # unused by Uzenet (its inputs arrive through the peer endpoint).
            a.command(f'LOGICAL CONFIG 32767 {sym["renderer_unbake"]//2} 1 4294967295 1')
            for name,size in [('jungle_fields',2),('last_present',2),('jungle_late_draws',2),
                              ('jungle_last_restore_bytes',2),('jungle_last_restore_runs',2),
                              ('jungle_stream_column',1),('jungle_stream_row',1),('draw_opaque_count',1)]:
                a.command(f'LOGICAL RANGE SRAM {sym[name]&4095} {size}')
            a.command('LOGICAL INPUT 0 1');a.command('LOGICAL START 0')
    for field in range(target*10+3000):
        now+=4
        for i,a in enumerate(apis):
            frame=lib.fixture_next(i)-120
            nes=route[frame][i] if 0<=frame<len(route) else (1|(64 if lib.fixture_next(i)%6<3 else 0)) if frame>=len(route) else 0
            uz=sum(v for bit,v in enumerate((128,64,32,16,8,4,1,256)) if nes&(1<<bit))
            a.commands([f'SET_INPUT 0 {uz} 65535','NET_SLICE 100000'])
        for i,a in enumerate(apis):
            a.wait()
            regs,wire,policy,v=a.commands(['READ_REGS',f'READ_MEM SRAM {sym["un_uart"]&4095} 42',f'READ_MEM SRAM {sym["network_phase"]&4095} 1','NET_PROBE'])
            if regs['pc']&0x7fff==sym['NetworkStepDone']//2:checkpoint(i)
            v=probe(i,response=v);phase=wire['values'][34]
            if phase==3 and not acks[i]:probe(i,'ACK 1');acks[i]=field+12
            if acks[i] and field>=acks[i] and not entered[i]:
                probe(i,'ACK 0');entered[i]=True
                probe(i,'RX '+' '.join(map(str,record(0x80,[85,78,4,2,255,1,0,13,12,40]))))
            assert phase!=7 or corrupted,('transport fault',i,field,read(i,'network_error'),read(i,'un_uart',42).hex())
            assert policy['values'][0]!=8 or corrupted,('policy fault',i,field,read(i,'network_error'),regs)
        lib.fixture_poll(now)
        for i in range(2):
            data=[]
            while True:
                b=lib.fixture_take(i)
                if b<0:break
                data.append(b)
            if data:
                if i==0 and steps[0]==100 and not dropped:dropped=True;continue
                probe(i,'RX '+' '.join(map(str,data)))
        if min(steps)>65 and not burst:
            probe(0,'RX '+' '.join(map(str,record(0xb0,[125]*24))));burst=True
        if field%100==0:print('Fields',field,'steps',steps,'phases',[read(i,'network_phase').hex() for i in range(2)],flush=True)
        if negative and matched>=200 and not corrupted:
            address=(sym['jungle_game']+Game.rng.offset)&4095
            current=apis[0].memory('SRAM',address,2)
            apis[0].command(f'WRITE_MEM SRAM {address} {current[0]^1} {current[1]}');corrupted=True
        if negative:
            if corrupted and all(lib.fixture_desync(i) and read(i,'network_phase')==b'\0' for i in range(2)):break
        elif matched>=target:break
    assert dropped and burst,(matched,steps,entered)
    if negative:assert corrupted and all(lib.fixture_desync(i) and read(i,'network_error')!=b'\0' for i in range(2))
    else:assert matched>=target,(matched,steps,entered)
    assert lib.fixture_forced_wait()
    if draw_trace:
        for i,a in enumerate(apis):a.command(f'LOGICAL EXPORT {D}/draw-trace-{i}.jsonl')
    (D/'inputs.json').write_text(json.dumps(inputs)+'\n')
    cleared=[]
    for i,a in enumerate(apis):
        g=Game.from_buffer_copy(read(i,'jungle_game',C.sizeof(Game)))
        cleared.append(dict(camera=g.camera,boss_phase=g.boss_phase,players=[g.player.x,g.player2.x],deaths=g.deaths))
        if require_clear:assert g.boss_phase==9,('Jungle not cleared',i,cleared[-1])
        counters={n:int.from_bytes(read(i,n,2 if n.startswith('jungle_') else 1),'little') for n in ('audio_underruns','pcm_underruns','video_misses','jungle_fields','jungle_presented','jungle_late_draws')}
        timing.append(counters)
        print('Final counters',i,counters,'steady',steady[i],flush=True)
        assert counters['audio_underruns']==counters['pcm_underruns']==counters['video_misses']==0,counters
        st=a.command('STACK_PROBE');st['gap_bytes']=st['minimum_sp']+1-(sym['__bss_end']&65535);minima.append(st)
        assert st['gap_bytes']>=64,st
        a.command('BREAK CLEAR ALL');a.frames(3);a.screenshot(D/f'jungle-peer-{i}.png')
    assert not stream_underflows,stream_underflows
    report=dict(input_route=str(route_file),require_full_clear=require_clear,minimum_stream_lead_columns=min_stream_lead,stream_underflows=stream_underflows,passed=True,matched_game_steps=matched,steps=steps,subframe_slices=field,steady=steady,timing=timing,progress=progress,
        final_game=cleared,full_jungle_clear=all(g['boss_phase']==9 for g in cleared),avr_host_steps=200 if negative else steps[0],checks=[lib.fixture_checks(i) for i in range(2)],
        checksum_wait_recovered=True,desync_detected=[bool(lib.fixture_desync(i)) for i in range(2)],
        corruption_injected=corrupted,returned_to_menu=[read(i,'runtime_mode')==b'\0' for i in range(2)],
        uart_pause_tail=13,hardware_rx_slots=2,lost_reply_recovered=dropped,escaped_notification=burst,stack=minima,
        uze_sha256=hashlib.sha256(image.read_bytes()).hexdigest(),hardware_tested=False,
        emulator_sha256=hashlib.sha256(emulator.read_bytes()).hexdigest(),
        backend='Real ESP endpoint; in-process peer transport; actual AVR game and timed UART/PA7')
    (O/report_name).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
finally:
    for a in apis:
        try:a.command('QUIT');a.close()
        except Exception:pass
    for p in procs:
        try:p.wait(timeout=3)
        except subprocess.TimeoutExpired:p.terminate();p.wait(timeout=3)
    for log in logs:log.close()
