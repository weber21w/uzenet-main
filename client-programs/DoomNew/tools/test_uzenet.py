"""Four AVR consoles, sequential bot replacement and timed UART/PA7 transport.

Requires build_uzenet_test_emulator.py and local Uzenet firmware.
This is an emulator integration test, not a live Internet/hardware test.
"""
import ctypes as C
import hashlib,json,os,shutil,socket,subprocess,time,argparse,signal
from pathlib import Path
from avr_test_support import symbols
from doom_emulator_api import Api
from PIL import Image
R=Path(__file__).resolve().parents[1]

def record(kind,payload):
    data=bytes([kind])+bytes(payload);v=0
    for b in data:
        v^=b
        for _ in range(8):v=((v<<1)^(7 if v&128 else 0))&255
    data+=bytes([v])
    return bytes([126])+b''.join(bytes([125,b^32]) if b in (125,126) else bytes([b]) for b in data)+bytes([126])

def main():
    ap=argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--emulator',type=Path,default=R/'flash_test/uzenet_emulator/emulator/cuzebox')
    ap.add_argument('--firmware',type=Path,default=Path('/mnt/c/uzenet-master/custom-firmware'))
    ap.add_argument('--map',default='E1M1',choices=['E1M1','MAP01','MAP07','MAP32','GDM03','DW501'])
    ap.add_argument('--bundle',type=Path,default=R/'default/MEGADOOM.UZE')
    ap.add_argument('--steps',type=int,default=300)
    ap.add_argument('--native-sim',type=Path,help='Compare host steps with the native gameplay library')
    a=ap.parse_args();D=R/'flash_test/uzenet_four'/a.map;D.mkdir(parents=True,exist_ok=True)
    (D/'result.json').unlink(missing_ok=True)
    N=a.firmware;sym=symbols(R/f'adpcm_{a.map.lower()}_net/DoomWireframe_{a.map}.elf')
    sizes={p[-1]:int(p[1],16) for l in subprocess.check_output(['avr-nm','-S',str(R/f'adpcm_{a.map.lower()}_net/DoomWireframe_{a.map}.elf')],text=True).splitlines() if len(p:=l.split())==4}
    elf=R/f'adpcm_{a.map.lower()}_net/DoomWireframe_{a.map}.elf'
    image=D/'program.bin'
    subprocess.run(['avr-objcopy','-O','binary',str(elf),str(image)],check=True)
    spans=image.read_bytes()[sym['net_spans']:sym['net_spans']+sizes['net_spans']]
    import struct
    spans=list(struct.iter_unpack('<HH',spans))
    libfile=D/'peer.so'
    subprocess.run(['cc','-std=c99','-O2','-fPIC','-shared','-I'+str(N/'include'),
        *[str(N/'src'/('un_'+n+'.c')) for n in ('wire','endpoint','services','game','client','direct','relay','pace','oob')],
        str(N/'tests/relay_crypto.c'),str(R/'tools/doom_network_peer_fixture.c'),'-lcrypto','-o',str(libfile)],check=True)
    lib=C.CDLL(str(libfile));lib.fixture_reset()
    native=None;native_ready=False;native_epoch=0;native_steps=0
    if a.native_sim:
        native=C.CDLL(str(a.native_sim.resolve()))
        native.doom_sim_init.argtypes=[C.c_char_p,C.c_uint16,C.c_uint8,C.c_uint8]
        assert native.doom_sim_init(str(a.bundle.resolve()).encode(),23,1,1)
        native_size=native.doom_sim_state(None,0)
    apis=[];processes=[];logs=[];seen={};steps=[0]*4;ack=[0]*4;entered=[False]*4
    matched=0;now=0;dropped=False;burst=False;minimum=[];enabled=1;last_epoch=0;stage_matches=0;admissions=[];takeovers={};human_inputs=[set() for _ in range(4)];human_positions=[set() for _ in range(4)]
    at_lines=[bytearray() for _ in range(4)];at_stage=[0]*4
    def read(i,n,k=1):return apis[i].memory('SRAM',sym[n],k)
    def probe(i,cmd=''):
        v=apis[i].command('NET_PROBE '+cmd)
        assert not v['overrun'],('UART overrun',i,v,
            'scanline',read(i,'vm23_scanline').hex(),
            'uart',read(i,'un_uart',98).hex())
        for b in v['tx']:
            if at_stage[i]==5:
                lib.fixture_byte(i,b,now);continue
            at_lines[i].append(b)
            if at_lines[i]==b'+++':at_lines[i].clear();continue
            if b!=10:continue
            line=bytes(at_lines[i]);at_lines[i].clear()
            if line==b'\r\n':continue
            commands=[b'AT\r\n',b'ATE0\r\n',b'AT+UART_CUR=115200,8,1,0,0\r\n',b'AT\r\n',b'AT+CIPSEND\r\n']
            assert line==commands[at_stage[i]],(i,at_stage[i],line)
            divisor=int.from_bytes(apis[i].memory('IO',0xc4,2),'little')
            assert divisor==(372 if at_stage[i]<3 else 30),(i,at_stage[i],divisor)
            reply=b'>' if at_stage[i]==4 else b'\r\nOK\r\n'
            at_stage[i]+=1
            apis[i].command('NET_PROBE RX '+' '.join(map(str,reply)))
        return v
    try:
        for i in range(4):
            folder=D/str(i);folder.mkdir(exist_ok=True)
            rom=folder/'MEGADOOM.UZE';shutil.copyfile(a.bundle,rom)
            with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
            cfg=folder/'config.cfg';cfg.write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\nAudioMasterVolume=0\nResidentBootloader=1\n')
            log=(folder/'emulator.log').open('w');logs.append(log)
            p=subprocess.Popen([str(a.emulator.resolve()),str(rom)],cwd=folder,
                env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'},stdout=log,stderr=log);processes.append(p)
            for _ in range(150):
                try:api=Api(port,False);break
                except OSError:assert p.poll() is None;time.sleep(.1)
            else:raise RuntimeError('Emulator startup')
            apis.append(api);api.sock.settimeout(60)
            api.command('LOAD_ROM WAIT '+str(rom));api.sock.settimeout(15)
            for _ in range(4):api.frames(300)
            def press(button):
                api.command(f'SET_INPUT 0 {button} 4');api.frames(4)
                api.command('SET_INPUT 0 0 4');api.frames(4)
            press(16) # Cold-start selection is MODE; move to MAP.
            for _ in range(['E1M1','MAP01','MAP07','MAP32','GDM03','DW501'].index(a.map)):press(128)
            press(32) # MODE defaults to UZENET on cold start.
            # This child-only address is beyond the small launcher image.
            assert sym['doom_net_begin']>12000
            api.command(f'BREAK SET {sym["doom_net_begin"]//2}')
            press(8);api.frames(2400)
            if api.command('READ_REGS')['pc']!=sym['doom_net_begin']//2:
                api.screenshot(D/f'entry-failed-{i}.png')
                (D/f'entry-ram-{i}.bin').write_bytes(api.memory('SRAM',0,4096))
                raise AssertionError(('not at network entry',i,api.command('READ_REGS'),api.command('CALLSTACK 12'),api.command('SD_STATUS')))
            api.command('NET_PROBE ON')
            api.command('BREAK CLEAR ALL');api.command('STEP_INTO');api.wait()
            api.command('STACK_PROBE CLEAR')
            api.command(f'BREAK SET {sym["doom_net_step_done"]//2}')
            os.kill(p.pid,signal.SIGSTOP)
        os.kill(processes[0].pid,signal.SIGCONT)
        for field in range(15000):
            now+=17
            for i,api in enumerate(apis[:enabled]):
                # Distinct player streams catch seat/order mistakes that two
                # identical controllers would hide.
                f=steps[i]+i*21;buttons=(16 if f%80<40 else 128) | (1 if f%35<8 else 0)
                if i==3 and 8<=steps[i]%16<12:buttons|=256
                api.command(f'SET_INPUT 0 {buttons} 10');api.frames(1)
                if api.command('READ_REGS')['pc']==sym['doom_net_step_done']//2:
                    tick=int.from_bytes(read(i,'sim_frame',2),'little')
                    ram=api.memory('SRAM',0,4096)
                    state=b''.join(bytes(ram[(address+j)&4095] for j in range(size)) for address,size in spans)
                    state+=api.memory('SPIRAM',0x4000,120)
                    if native and i==0:
                        expected=state+bytes(native_size-len(state))
                        if native_ready and native_epoch==lib.fixture_epoch():
                            native.doom_sim_step(read(0,'un_uart',15)[3:15],lib.fixture_humans())
                            actual=C.create_string_buffer(native_size)
                            assert native.doom_sim_state(actual,native_size)==native_size
                            if actual.raw!=expected:
                                (D/'native-expected.bin').write_bytes(expected)
                                (D/'native-actual.bin').write_bytes(actual.raw)
                                raise AssertionError(('native gameplay diverged',tick,
                                    [(j,x,y) for j,(x,y) in enumerate(zip(expected,actual.raw)) if x!=y][:20]))
                            native_steps+=1
                        assert native.doom_sim_restore(expected,native_size,lib.fixture_humans())
                        native_ready=True;native_epoch=lib.fixture_epoch()
                    player=bytes(ram[(sym['players']+32*i+j)&4095] for j in range(32))
                    if enabled==4:
                        human_inputs[i].add(ram[(sym['prev_input']+i)&4095])
                        human_positions[i].add(player[:8]+player[12:14])
                    if i in takeovers and not takeovers[i]['verified']:
                        assert player[28]==2,(i,'lost bot score',player.hex())
                        if i==3:assert player[14]==0 and player[26],('lost dead bot state',player.hex())
                        takeovers[i]['verified']=True
                    if i in takeovers and takeovers[i]['dead'] and player[14] and not player[26]:
                        takeovers[i]['respawned']=True
                    steps[i]+=1
                    if lib.fixture_phase()!=1:
                        key=(lib.fixture_epoch(),tick)
                        seen.setdefault(key,{})[i]=state
                        if len(seen[key])==enabled:
                            values=seen.pop(key)
                            assert len(set(values.values()))==1,('desync',key,[(k,hashlib.sha256(v).hexdigest()) for k,v in values.items()])
                            stage_matches+=1
                            if enabled==4:matched+=1
                    api.command('BREAK CLEAR ALL');api.command('STEP_INTO');api.wait()
                    api.command(f'BREAK SET {sym["doom_net_step_done"]//2}')
                probe(i)
                phase=read(i,'un_uart',42)[34]
                if phase==3 and not ack[i]:probe(i,'ACK 1');ack[i]=field+3
                if ack[i] and field>=ack[i] and not entered[i]:
                    probe(i,'ACK 0');probe(i,'RX '+' '.join(map(str,record(0x80,[85,78,4,2,255,1,0,13,12,40]))));entered[i]=True
                assert phase!=7,('transport fault',i,field,phase,read(i,'un_uart',98).hex())
            lib.fixture_poll(now)
            for i in range(enabled):
                data=[]
                while (b:=lib.fixture_take(i))>=0:data.append(b)
                if data:
                    if i==0 and enabled==4 and matched>10 and not dropped:dropped=True;continue
                    probe(i,'RX '+' '.join(map(str,data)))
            if enabled==4 and matched>20 and not burst:
                probe(0,'RX '+' '.join(map(str,record(0xb0,[125]*24))));burst=True
            if lib.fixture_epoch()!=last_epoch:
                native_ready=False
                last_epoch=lib.fixture_epoch();seen.clear();stage_matches=0
                admissions.append(dict(epoch=last_epoch,host_tick=steps[0]))
                # Inherit non-default scores and an already dead bot without
                # respawning/restarting the match as part of admission.
                slot=last_epoch
                player=bytearray(read(0,'players',128)[slot*32:(slot+1)*32])
                player[30]=1
                player[14]=0 if slot==3 else 77
                player[15]=23;player[26]=1 if slot==3 else 0
                player[28]=2;player[29]=0 if slot==3 else 60
                apis[0].command(f"WRITE_MEM SRAM {sym['players']+slot*32} "+' '.join(map(str,player)))
                takeovers[slot]=dict(dead=slot==3,verified=False,respawned=False)
            if enabled<4 and stage_matches>=30:
                enabled+=1;stage_matches=0;seen.clear()
                os.kill(processes[enabled-1].pid,signal.SIGCONT)
            if field%200==0:print('fields',field,'steps',steps,'entered',entered,flush=True)
            if matched>=a.steps:break
        assert at_stage==[5]*4,at_stage
        assert matched>=a.steps and dropped and burst,(matched,steps,entered)
        for i,api in enumerate(apis):
            v=api.command('STACK_PROBE');v['gap']=v['minimum_sp']+1-sym['__bss_end'];assert v['gap']>=32,v;minimum.append(v)
            api.screenshot(D/f'gameplay-{i}.png')
            # Headless SDL capture can be blank; retain the actual scanout
            # framebuffer as well (Mode 23 stores eight rows per byte).
            address=int.from_bytes(read(i,'front_buffer',2),'little')
            pixels=api.memory('SRAM',address,1024)
            picture=Image.new('L',(128,64))
            picture.putdata([255 if pixels[(y//8)*128+x]&(1<<(y%8)) else 0
                             for y in range(64) for x in range(128)])
            picture.resize((512,256),Image.Resampling.NEAREST).save(D/f'framebuffer-{i}.png')
        assert lib.fixture_epoch()==3 and lib.fixture_humans()==15
        assert all(v["verified"] for v in takeovers.values()),takeovers
        assert takeovers[3]['respawned'],('dead bot could not respawn',takeovers)
        assert all(len(v)>1 for v in human_inputs),human_inputs
        assert all(len(v)>1 for v in human_positions),list(map(len,human_positions))
        expected=[b'D3THADD3R',b'UK PLAYER',b'GUEST-3',b'LONGPLAYERNA']
        player_names=[]
        for i in range(4):
            values=read(i,'names',48)
            actual=[values[j*12:(j+1)*12].rstrip(b'\0') for j in range(4)]
            assert actual==expected,('player names',i,actual)
            player_names.append([v.decode() for v in actual])
        # Render the verified roster without the test's lockstep breakpoints.
        for api in apis:
            api.command('BREAK CLEAR ALL');api.command('SET_INPUT 0 0 100')
            api.command(f"WRITE_MEM SRAM {sym['game_menu']} 1")
        def draw(label):
            nonlocal now
            for _ in range(24):
                now+=17
                for i,api in enumerate(apis):api.frames(1);probe(i)
                lib.fixture_poll(now)
                for i in range(4):
                    data=[]
                    while (b:=lib.fixture_take(i))>=0:data.append(b)
                    if data:probe(i,'RX '+' '.join(map(str,data)))
            address=int.from_bytes(read(0,'front_buffer',2),'little')
            pixels=apis[0].memory('SRAM',address,1024)
            assert sum(v.bit_count() for v in pixels[:384])>80,('stale name layout',label)
            picture=Image.new('L',(128,64))
            picture.putdata([255 if pixels[(y//8)*128+x]&(1<<(y%8)) else 0 for y in range(64) for x in range(128)])
            picture.resize((768,384),Image.Resampling.NEAREST).save(D/(label+'.png'))
        draw('names-scoreboard')
        for api in apis:
            api.command(f"WRITE_MEM SRAM {sym['match_over']} 1")
            api.command(f"WRITE_MEM SRAM {sym['match_winner']} 0")
        draw('names-results')
        report=dict(map=a.map,admissions=admissions,takeovers=takeovers,human_input_patterns=list(map(len,human_inputs)),human_positions=list(map(len,human_positions)),snapshot_bytes=[lib.fixture_snapshot(i) for i in range(4)],matched_steps=matched,steps=steps,lost_reply_recovered=dropped,
            escaped_burst=burst,stack=minimum,player_names=player_names,native_matching_steps=native_steps,hardware_tested=False,
            rom_sha256=hashlib.sha256(a.bundle.read_bytes()).hexdigest())
        (D/'result.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
    finally:
        for p in processes:
            try:os.kill(p.pid,signal.SIGCONT)
            except ProcessLookupError:pass
        for api in apis:
            try:api.command('QUIT');api.close()
            except Exception:pass
        for p in processes:
            try:p.wait(timeout=3)
            except subprocess.TimeoutExpired:p.terminate();p.wait(timeout=3)
        for log in logs:log.close()

if __name__=='__main__':main()
