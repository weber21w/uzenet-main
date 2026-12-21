"""Two real AVR games, actual UzeNet v4 endpoints, timed UART and PA7.

Run with Linux or WSL Python and a CUzeBox build with NET_PROBE and STACK_PROBE.
All games, SD files, endpoint builds and reports stay in this workspace.
No live Room service, device firmware or user emulator is changed.
"""
import ctypes as C,json,os,shutil,socket,subprocess,time
from pathlib import Path
from tempfile import TemporaryDirectory
from make_support import pack_beach_fixture
from emulator_test import Api,ROOT
from test_scanout import symbols

def main():
    out=ROOT/'default/network-test';out.mkdir(exist_ok=True)
    firmware=Path(os.environ.get('UZENET_FIRMWARE',ROOT.parents[2]/'uzenet-master/custom-firmware'))
    emulator=Path(os.environ.get('CUZEBOX_NET_PROBE',ROOT.parent/'Amoebax/default/network-test/emulator/cuzebox')).resolve()
    fixture=TemporaryDirectory(prefix='ladx-network-')
    fixture_root=Path(fixture.name)
    source=ROOT/'default/combat'
    sources=[firmware/'src'/f'un_{n}.c' for n in ('wire','endpoint','services','game','client','direct','relay','pace','oob')]
    subprocess.run(['gcc','-std=c99','-O2','-Wall','-Wextra','-Werror','-fPIC','-shared','-I'+str(firmware/'include'),*map(str,sources),
                    str(firmware/'tests/relay_crypto.c'),str(ROOT/'tools/network_fixture.c'),'-lcrypto','-o',str(out/'peer.so')],check=True)
    lib=C.CDLL(str(out/'peer.so'));lib.fixture_reset();s=symbols('combat')
    apis=[];procs=[];logs=[];steps=[0,0];at=[bytearray(),bytearray()];replies=[[],[]];ack=[0,0];entered=[False,False]
    boot_commands=[b'+++',b'AT\r\n',b'AT+UART_CUR=57600,8,1,0,0\r\n',b'AT\r\n',b'AT+CIPSEND\r\n']
    active=[True,False];now=0;field=0;lost=False;started=False;assisted=False;disconnected=False;rejoined=False
    report={'passed':False};readied=False;chat_stage=0;chat_received=False;solo_updates=0
    def read(i,n,k=1):return int.from_bytes(apis[i].memory('SRAM',s[n],k),'little')
    def write(i,n,v,offset=0):apis[i].command(f'WRITE_MEM SRAM {s[n]+offset} '+' '.join(map(str,v)))
    def probe(i,args=''):
        p=apis[i].command('NET_PROBE '+args)
        assert not p['overrun'],(i,p)
        for b in p['tx']:
            if steps[i]<5:
                divider=int.from_bytes(apis[i].memory('IO',0xc4,2),'little')
                assert divider==(372 if steps[i]<3 else 61),(i,steps[i],divider)
                at[i].append(b);expected=boot_commands[steps[i]]
                assert expected.startswith(at[i]),(i,steps[i],bytes(at[i]))
                if bytes(at[i])==expected:
                    if steps[i] in (1,3):replies[i]+=list(b'\r\nOK\r\n')
                    elif steps[i]==4:replies[i]+=list(b'\r\nOK\r\n>')
                    steps[i]+=1;at[i].clear()
            else:lib.fixture_byte(i,b,now)
        return p
    def record(kind,payload):
        data=bytes([kind])+bytes(payload);crc=0
        for b in data:
            crc^=b
            for _ in range(8):crc=((crc<<1)^(7 if crc&128 else 0))&255
        return bytes([126])+b''.join(bytes([125,b^32]) if b in (125,126) else bytes([b]) for b in data+bytes([crc]))+bytes([126])
    def pump():
        nonlocal now,lost
        now+=17
        for i,a in enumerate(apis):
            a.frames(1)
            if active[i]:
                probe(i)
                if replies[i]:reply=replies[i];replies[i]=[];probe(i,'RX '+' '.join(map(str,reply)))
                serial_phase=a.memory('SRAM',s['net_serial']+34,1)[0]
                if serial_phase==3 and not ack[i]:probe(i,'ACK 1');ack[i]=field+3
                if ack[i] and field>=ack[i] and not entered[i]:
                    probe(i,'ACK 0');probe(i,'RX '+' '.join(map(str,record(128,[85,78,4,2,255,1,0,7,6,40]))));entered[i]=True
                assert read(i,'net_phase')!=7,(i,field,'network fault',serial_phase,steps,bytes(at[i]),list(a.memory('SRAM',s['net'],46)))
            assert not read(i,'live_error') and not read(i,'live_missed'),(i,field,read(i,'live_error'),read(i,'live_missed'))
            assert not read(i,'music_underruns',2)
        lib.fixture_poll(now)
        for i in range(2):
            if not active[i]:continue
            data=[]
            while (b:=lib.fixture_take(i))>=0:data.append(b)
            if data:
                if i==0 and lib.fixture_records()>20 and not lost:lost=True
                else:probe(i,'RX '+' '.join(map(str,data)))
    try:
        for i in range(2):
            folder=fixture_root/str(i);folder.mkdir()
            (out/str(i)).mkdir(exist_ok=True)
            # Start on the real beach art/physics, skipping only the walking route.
            if i==0:pack_beach_fixture(source,folder/'LINKAWAK.UZE')
            else:shutil.copy2(fixture_root/'0/LINKAWAK.UZE',folder/'LINKAWAK.UZE')
            with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
            (folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\nSpiRamPagesMode=3\nRenderPath=3\nFrameMerge=0\n')
            log=(out/str(i)/'emulator.log').open('w');logs.append(log)
            proc=subprocess.Popen([str(emulator),str(folder/'LINKAWAK.UZE')],cwd=folder,stdout=log,stderr=log,
                env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy','SDL_RENDER_DRIVER':'software'})
            procs.append(proc)
            for _ in range(150):
                try:api=Api(port,pad8='ReadButtons8' in symbols('combat'));break
                except OSError:assert proc.poll() is None;time.sleep(.1)
            else:raise RuntimeError('emulator startup')
            apis.append(api);api.command('LOAD_ROM WAIT '+(folder/'LINKAWAK.UZE').as_posix());api.wait_adventure(s)
            api.command('SET_INPUT 0 8 2');api.frames(120)
            write(i,'created',[1]);write(i,'opening_done',[1]);write(i,'shields',[1]);write(i,'swords',[1 if i==0 else 0]);write(i,'owl_seen',[1])
            write(i,'names',list(b'\x0b\x08\x0d\x0a\x34' if i==0 else b'\x0c\x00\x11\x08\x0d'))
            api.command('SET_INPUT 0 256 2');api.frames(240)
            assert read(i,'screen')==4 and read(i,'live_enabled') and not read(i,'live_error')
            write(i,'opening_room',[1]);write(i,'world_room',[0xf2]);write(i,'actors',[32+i*48,32,3,6,0,0]);write(i,'entity_count',[0])
            api.frames(3);api.command('STACK_PROBE CLEAR')
        probe(0,'ON');apis[0].command('SET_INPUT 0 12 2');solo_updates=read(0,'live_updates',2)
        for field in range(2000):
            pump()
            if field==150:
                apis[0].command('SET_INPUT 0 128 8');report['solo_x_before']=read(0,'actors')
            if field==165:
                assert read(0,'actors')>report['solo_x_before'];report['local_input_without_peer']=True
            if not started and read(0,'net_phase')==6 and field>260:
                assert not read(0,'link_ready') and read(0,'live_updates',2)-solo_updates>100
                # Solo simulation continues before a second console starts networking.
                active[1]=True;probe(1,'ON');apis[1].command('SET_INPUT 0 12 2');started=True
                report['solo_start']=True;report['late_join_field']=field
            if started and not readied and all(read(i,'link_ready') and read(i,'link_named') for i in range(2)):
                assert read(1,'swords')&1
                assert apis[0].memory('SPIRAM',0x1f000,6)==b'MARIN\0'
                assert apis[1].memory('SPIRAM',0x1f000,6)==b'LINK \0'
                readied=True;report['late_join']=True
                write(0,'cave_chests',[1]);write(0,'wallets',[50,0]);write(0,'actors',[80,32,3,6,0,0])
                write(0,'forest_seen',[1])
                write(1,'actors',[32,32,3,6,0,0]);write(1,'actors',[92,32,0,1,25,0],6);write(1,'entity_count',[1])
                report['joined_at']=field
                print('Joined:',field,'poses',list(apis[1].memory('SRAM',s['link_peer'],5)),flush=True)
            if readied and not assisted and field==report['joined_at']+80:
                apis[0].command('SET_INPUT 0 256 2')
            if readied and not assisted and field>report['joined_at']+300:raise AssertionError('Remote sword intent timed out')
            if readied and not assisted and field>report['joined_at']+80 and not apis[1].memory('SRAM',s['actors']+9,1)[0]:
                assisted=True;report['remote_sword_assist']=True;report['assist_at']=field
                assert not read(1,'attack') and read(1,'wallets',2)==50 and read(1,'forest_seen')&1
                write(1,'actors',[92,32,0,1,25,0],6);write(0,'bufferedKey',[13]);chat_stage=1
            if assisted and not chat_received and field>report['assist_at']+2 and field%3==0:
                if chat_stage==1:write(0,'bufferedKey',[72]);chat_stage=2
                elif chat_stage==2:write(0,'bufferedKey',[73]);chat_stage=3
                elif chat_stage==3:write(0,'bufferedKey',[13]);chat_stage=4
                if read(1,'chat_received')>=2:
                    chat_received=True;report['chat']=True;report['chat_at']=field
            if assisted and not chat_received and field>report['assist_at']+350:
                raise AssertionError(('Chat timed out',[{n:read(i,n) for n in ('chat_edit','chat_send','chat_received','chat_ack','chat_length')} for i in range(2)]))
            if chat_received and not disconnected and field>report['chat_at']+100:
                assert read(1,'wallets',2)==50 and apis[1].memory('SRAM',s['actors']+9,1)[0]==1
                report['duplicate_swing_ignored']=True
                apis[1].command('SET_INPUT 0 3076 2');lib.fixture_leave(1);active[1]=False;disconnected=True
                report['disconnect_at']=field
            if disconnected and not rejoined and field>report['disconnect_at']+240:
                assert not read(0,'link_ready') and read(0,'swords')&1 and not read(1,'link_role')
                write(1,'swords',[0]);write(1,'cave_chests',[0]);write(1,'wallets',[0,0]);write(1,'names',[19,0,17,8,13])
                steps[1]=len(boot_commands) if read(1,'um_session_reusable') else 0
                at[1].clear();ack[1]=0;entered[1]=False;active[1]=True;probe(1,'ON')
                apis[1].command('SET_INPUT 0 12 2');rejoined=True;report['rejoin_at']=field
            if rejoined and field>report['rejoin_at']+250 and all(read(i,'link_named') and read(i,'link_ready') for i in range(2)):
                assert read(1,'swords')&1 and read(1,'wallets',2)==50
                assert apis[0].memory('SPIRAM',0x1f000,6)==b'TARIN\0'
                report['replacement_player']=True;break
            if field%100==0:print('Network field',field,'phase',[read(i,'net_phase') for i in range(2)],'ready',[read(i,'link_ready') for i in range(2)],
                'attacks',lib.fixture_attacks(),'swing',read(0,'attack'),'seen',read(1,'assist_nonce'),'enemy',list(apis[1].memory('SRAM',s['actors']+6,6)),flush=True)
        assert report.get('replacement_player') and assisted and lost,report
        # Same native six-slot load as the forest test, now with a visible
        # seventh remote actor and both actual UART endpoints still active.
        write(0,'actors',[73,97,3,6,0,0]);write(0,'entity_count',[0])
        updates=read(1,'live_updates',2);peak=0
        for frame in range(128):
            kind=27 if frame<64 else 28;extra=int(frame>=64)
            write(1,'actors',[9,9,3,6,0,0,41,25,3,2,kind,20,89,57,2,2,kind,20,121,89,0,2,11,20,49,57,3,1,12,0,105,9,2,extra,28,20,9,81,1,extra,28,20])
            write(1,'entity_count',[6]);write(1,'attack',[12]);write(1,'invincible',[0])
            pump();peak=max(peak,read(1,'live_count'))
        prepared=(read(1,'live_updates',2)-updates)&65535
        assert prepared>=126 and peak>=40,(prepared,peak)
        report['network_stress']={'frames':128,'prepared':prepared,'peak_tiles':peak,'missed_frames':0}
        write(1,'entity_count',[0]);write(1,'attack',[0]);write(1,'actors',[32,32,3,6,0,0]);write(0,'actors',[80,32,3,6,0,0])
        for _ in range(40):pump()
        # Compare the actual packed framebuffer against source room art,
        # original ROM HUD and two separately colored native Link sprites.
        from original_hud import render as hud_reference
        from export_ladx import rgb_dac
        from PIL import Image
        raw=(source/'RF2.DAT').read_bytes();pal=apis[1].memory('SRAM',s['live_palette'],128);attrs=apis[1].memory('SRAM',s['attributes'],360)
        expected=[]
        for y in range(144):
            for x in range(160):
                c=y//8*20+x//8;b=raw[c*32+y%8*4+x%8//2];v=(b>>(0 if x&1 else 4))&15
                expected.append(pal[attrs[c]*16+v])
        def overlay(x,y,g,remote=False):
            for yy in range(16):
                for xx in range(16):
                    b=raw[12408+g*128+yy*8+xx//2];v=(b>>(0 if xx&1 else 4))&15
                    if v:expected[(y+yy)*160+x+xx]=pal[attrs[(y+yy)//8*20+(x+xx)//8]*16+(v|8 if remote else v)]
        local=apis[1].memory('SRAM',s['actors'],4);peer=apis[1].memory('SRAM',s['link_peer'],5)
        overlay(local[0],local[1],read(1,'opening_graphic'));overlay(peer[2],peer[3],peer[4]&31,True)
        expected[128*160:]=hud_reference(local[3],read(1,'wallets',2),True,True)
        fb=apis[1].memory('SPIRAM',0x12000,11520)
        actual=[pal[attrs[y//8*20+x//8]*16+((fb[y*80+x//2]>>(0 if x&1 else 4))&15)] for y in range(144) for x in range(160)]
        assert actual==expected,('Peer compositor pixels',sum(a!=b for a,b in zip(actual,expected)))
        im=Image.new('RGB',(160,144));im.putdata(list(map(rgb_dac,actual)));im.resize((480,432),Image.Resampling.NEAREST).save(out/'two-players.png')
        report['ghost_pixels_verified']=23040
        # Live networking also runs inside cooperative SD loaders. Exercise
        # those deeper stacks and continuous music without stopping the peer.
        apis[0].command('SET_INPUT 0 4 2')
        for _ in range(240):
            pump()
            if read(0,'screen')==1 and read(0,'live_enabled'):break
        else:raise AssertionError('Online file menu load')
        apis[0].command('SET_INPUT 0 256 2')
        for _ in range(240):
            pump()
            if read(0,'screen')==4 and read(0,'live_enabled'):break
        else:raise AssertionError('Online gameplay load')
        for _ in range(40):pump()
        report['online_asset_loads']=True
        stacks=[a.command('STACK_PROBE') for a in apis];gaps=[p['minimum_sp']+1-s['__bss_end'] for p in stacks]
        assert min(gaps)>=64,(gaps,stacks)
        report.update(passed=True,frames=field,lost_uart_reply_recovered=lost,delayed_records=lib.fixture_records(),dropped_records=lib.fixture_dropped(),duplicate_records=lib.fixture_duplicates(),
                      stack_gap=gaps,uart_overruns=0,baud=57600,physical_hardware_tested=False)
    except Exception as exc:report['error']=repr(exc);raise
    finally:
        (out/'results.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2),flush=True)
        for a in apis:a.close()
        for p in procs:
            p.terminate()
            try:p.wait(timeout=5)
            except subprocess.TimeoutExpired:p.kill();p.wait()
        for log in logs:log.close()
        fixture.cleanup()

if __name__=='__main__':main()
