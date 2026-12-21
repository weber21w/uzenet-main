"""Two isolated CUzeBox processes, connected through the real UART TCP route.

Uses player input for late join/leave and native chest interaction. Memory
fixtures only skip the opening story and place Link at already-walkable edges.
Never attaches to or changes an emulator started by the user.
"""
import json,os,shutil,socket,subprocess,time,threading
from pathlib import Path
from emulator_test import Api,ROOT
from paths import emulator_command
from tempfile import TemporaryDirectory
from test_scanout import symbols

def free_port():
    with socket.socket() as s:s.bind(('127.0.0.1',0));return s.getsockname()[1]

def main():
    out=ROOT/'default/link-test';out.mkdir(exist_ok=True)
    fixture=TemporaryDirectory(prefix='ladx-link-')
    source=ROOT/'default/combat';sym=symbols('combat');port=free_port()
    procs=[];apis=[];logs=[];report={'passed':False}
    def read(i,n,k=1):return int.from_bytes(apis[i].memory('SRAM',sym[n],k),'little')
    def write(i,n,v,off=0):apis[i].command(f'WRITE_MEM SRAM {sym[n]+off} '+' '.join(map(str,v)))
    def frames(n):
        for _ in range(n):
            for api in apis:api.frames(1)
    def press(i,mask,n=2,wait=5):
        apis[i].command(f'SET_INPUT 0 {mask} {n}');frames(n+wait)
    def until(test,limit=240):
        for _ in range(limit):
            if test():return
            frames(1)
        raise AssertionError({'timeout':{i:{n:read(i,n,2 if n in ('link_nonce','link_peer_nonce','link_token') else 1) for n in ('screen','link_role','link_ready','link_named','link_age','link_rx_head','link_rx_tail','link_nonce','link_peer_nonce','link_token','live_error','live_missed')} for i in range(2)},'serial':[a.command('SERIAL_STATUS') for a in apis]})
    def ready_scene(i):until(lambda:read(i,'live_enabled') and not read(i,'scroll_state'))
    def name(i):return apis[i].memory('SPIRAM',0x1f000,6)
    def room(i,dest,direction):
        origin=read(i,'world_room');src=(source/f'R{origin:02X}.DAT').read_bytes();dst=(source/f'R{dest:02X}.DAT').read_bytes()
        def stand(raw,x,y):return all(raw[11880+yy//16*10+xx//16] in (0,2,3,5,6,9,10) for xx in (x+3,x+12) for yy in (y+8,y+15))
        for p in range(16,97):
            start=(143 if direction==3 else 1,p) if direction>=2 else (p,1 if direction==1 else 111)
            end=(0 if direction==3 else 144,p) if direction>=2 else (p,112 if direction==1 else 0)
            edge=(144 if direction==3 else 0,p) if direction>=2 else (p,0 if direction==1 else 112)
            if stand(src,*start) and stand(src,*edge) and stand(dst,*end):break
        else:raise AssertionError(('No edge',origin,dest))
        write(i,'actors',[*start,direction,6,0,0]);write(i,'entity_count',[0]);press(i,(32,16,64,128)[direction],1,3)
        until(lambda:read(i,'world_room')==dest and not read(i,'scroll_state'));frames(3)
    try:
        for i in range(2):
            folder=Path(fixture.name)/str(i);folder.mkdir()
            (out/str(i)).mkdir(exist_ok=True)
            shutil.copy2(ROOT/'default/LINKAWAK.UZE',folder/'LINKAWAK.UZE')
            (folder/'eeprom.bin').write_bytes(bytes([255])*2048)
            api_port=free_port()
            (folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={api_port}\nFrameRateLimiter=0\nAudioMasterVolume=0\nSpiRamPagesMode=3\nRenderPath=3\nFrameMerge=0\nSerialRoute=5\nUartProfile=1\nTcpSerialHost=127.0.0.1\nTcpSerialPort={port}\nTcpSerialMode={1 if i==0 else 0}\nTcpSerialAutoReconnect=1\n')
            startup=None
            if os.name=='nt':
                startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
            log=open(out/str(i)/'emulator.log','w');logs.append(log)
            procs.append(subprocess.Popen(emulator_command(folder/'LINKAWAK.UZE'),cwd=folder,startupinfo=startup,stdout=log,stderr=log))
            deadline=time.monotonic()+30
            while True:
                try:api=Api(api_port,pad8='ReadButtons8' in sym);break
                except (OSError,ValueError):
                    if time.monotonic()>deadline:raise
                    time.sleep(.1)
            apis.append(api);api.command('LOAD_ROM WAIT '+(folder/'LINKAWAK.UZE').as_posix());api.wait_adventure(sym)
            for setting,value in (('TCP_HOST','127.0.0.1'),('TCP_PORT',port),('TCP_MODE',1 if i==0 else 0),('UART_PROFILE',1),('ROUTE',5)):
                api.command(f'SERIAL_SET {setting} {value}')
            assert api.command('SERIAL_STATUS')['route']==5
        for i in range(2):
            ready_scene(i);write(i,'created',[7]);write(i,'opening_done',[7]);write(i,'names',[11,8,13,10,52] if i==0 else [12,0,17,8,13]);write(i,'names',[25,4,11,3,0],5)
            press(i,8,2,120);ready_scene(i);press(i,256,2,120);ready_scene(i)
            assert read(i,'screen')==4 and read(i,'link_role')==0
        write(0,'shields',[1]);write(0,'swords',[1]);write(0,'forest_seen',[1])
        write(0,'actors',[72,95]);press(0,32,2,120);ready_scene(0)
        assert read(0,'world_room')==0xa2
        guard_start=sym['__bss_end'];guard_ends=[]
        for api in apis:
            end=min(4096,api.command('READ_REGS')['sp']-48);guard_ends.append(end)
            assert end-guard_start>=64
            for address in range(guard_start,end,64):api.command(f'WRITE_MEM SRAM {address} '+' '.join(['165']*min(64,end-address)))
        # Start cable play after both players have already entered solo play.
        press(0,4|1024);press(1,4|2048)
        until(lambda:all(read(i,'link_ready') and read(i,'link_named') for i in range(2)))
        until(lambda:read(1,'swords')&1 and read(1,'shields')&1)
        assert name(0)==b'MARIN\0' and name(1)==b'LINK \0'
        assert read(0,'world_room')==0xa2 and not read(1,'opening_room')
        report['late_join']=True;report['spi_names']=[name(i).decode().rstrip('\0') for i in range(2)]
        print('Late join, equipment and SPI names passed',flush=True)
        # Decoded keyboard input seam: physical Uzebus adapter is not attached
        # to this test machine. Chat itself crosses the real emulator UART.
        def key(i,c):write(i,'bufferedKey',[c]);frames(2)
        def banner(i,text):
            text=text.upper().ljust(20)[:20]
            until(lambda:read(i,'live_banner') and not read(i,'banner_build') and apis[i].memory('SPIRAM',0x1f010,20)==text.encode(),limit=500)
            frames(2)
            font=(source/'TEXTFONT.DAT').read_bytes();expected=bytearray(640)
            for x,c in enumerate(text):
                glyph=ord(c)-65 if 'A'<=c<='Z' else 0x70+ord(c)-48 if '0'<=c<='9' else {':':0x42,'!':0x3d,'?':0x3c,'.':0x3b,',':0x3a,'-':0x3f,"'":0x40}.get(c,0x7e)
                for y in range(8):expected[y*80+x*4:y*80+x*4+4]=font[glyph*32+y*4:glyph*32+y*4+4]
            assert apis[i].memory('SPIRAM',0x10000+(read(i,'live_banner')<<8),640)==expected,('banner pixels',i,text)
            from PIL import Image
            from export_ladx import rgb_dac
            image_path=out/('chat.png' if ':' in text else f'join-{i}.png')
            raw_path=image_path.with_suffix('.bmp');apis[i].screenshot(raw_path)
            raw=Image.open(raw_path).convert('RGB')
            actual=[raw.getpixel((8+int((x+.5)*624/160),41+y)) for y in range(144) for x in range(160)]
            pal=apis[i].memory('SRAM',sym['live_palette'],128)
            desired=[rgb_dac(pal[112+((expected[y*80+x//2]>>(0 if x&1 else 4))&15)]) for y in range(8) for x in range(160)]
            assert actual[136*160:]==desired,'Actual banner scanout pixels'
            image=Image.new('RGB',(160,144));image.putdata(actual);image.resize((480,432),Image.Resampling.NEAREST).save(image_path)
        banner(0,'MARIN HAS JOINED');banner(1,'LINK  HAS JOINED')
        hud=apis[1].memory('SPIRAM',0x14a80,640)
        key(0,13)
        for c in b'HELLO 12X':key(0,c)
        key(0,8);key(0,ord('3'));key(0,13)
        until(lambda:read(1,'chat_pending') and not read(0,'chat_send'))
        banner(1,'LINK : HELLO 123')
        assert apis[1].memory('SPIRAM',0x14a80,640)==hud,'Banner damaged underlying HUD'
        frames(200);assert not read(1,'live_banner'),'Repeated names redisplayed join banner'
        key(0,13);key(0,ord('X'));key(0,27)
        assert not read(0,'chat_edit') and not read(0,'chat_send')
        key(1,13);key(1,ord('X'))
        key(0,13)
        for c in b'HI!':key(0,c)
        key(0,13)
        until(lambda:read(1,'chat_pending') and not read(0,'chat_send'))
        assert read(1,'chat_edit'),'Incoming chat interrupted composition'
        key(1,27);banner(1,'LINK : HI!');frames(200)
        message=b'ABCDEFGHIJKLM' + b'NOPQRSTUVWXYZ0123456' + b'789 END'
        key(0,13)
        for c in message:key(0,c)
        key(0,13);until(lambda:not read(0,'chat_send'),limit=500)
        banner(1,'LINK : ABCDEFGHIJKLM')
        # Pages stay visible, then replace the same row in order.
        held=read(1,'live_banner');frames(80);assert read(1,'live_banner')==held
        banner(1,'NOPQRSTUVWXYZ0123456');banner(1,'789 END');frames(200)
        report['chat']={'join_pixels':True,'uart_message_pixels':True,'backspace_escape':True,'hud_preserved':True,'keyboard_input':'decoded key injection; physical adapter not tested'}
        print('Join banner, keyboard editing, UART chat and HUD restoration passed',flush=True)
        # Peer dialogues remain personal while an actual remote reward arrives.
        write(1,'actors',[112,80,1,6,0,0]);press(1,256)
        talking=read(1,'dialogue');assert talking
        write(0,'world_room',[0x90]);write(0,'actors',[96,0,1,6,0,0]);press(0,16,2,120);ready_scene(0)
        room(0,0x70,1);room(0,0x71,3)
        # Keep the peer running while the existing AVR deadline test exercises
        # six entity slots. Its actual UART packets share the sprite budget.
        stop=threading.Event();errors=[]
        def peer():
            try:
                frame=0
                while not stop.is_set():
                    phase=frame%120
                    if phase in (0,56):write(1,'bufferedKey',[13])
                    elif 4<=phase<=52 and phase%4==0:write(1,'bufferedKey',[65+phase//4-1])
                    apis[1].frames(1);frame+=1
            except Exception as e:errors.append(e)
        worker=threading.Thread(target=peer);worker.start()
        try:
            from check_east import check as stress
            def typing(frame):
                if frame in (0,56):write(0,'bufferedKey',[13])
                elif 4<=frame<=52 and frame%4==0:write(0,'bufferedKey',[65+frame//4-1])
            report['linked_stress']=stress(apis[0],out/'0',during_frame=typing)
        finally:stop.set();worker.join(timeout=15)
        assert not worker.is_alive() and not errors,errors
        assert read(0,'forest_chests')&1
        until(lambda:read(1,'forest_chests')&1)
        assert read(1,'dialogue')==talking and read(1,'seashells')==1
        frames(125);assert read(1,'seashells')==1,'Repeated snapshot duplicated reward'
        report['chest_shared_once']=True;report['independent_dialogue']=True
        print('Linked sprite timing, native chest and independent dialogue passed',flush=True)
        # A second byte of permanent facts carries the four new shell bits.
        # Local collection is covered by check_objects --shells-only; here
        # exercise their actual UART transport, merge and late-join replay.
        apis[0].command('WRITE_MEM SPIRAM 102482 63');write(0,'seashells',[5])
        until(lambda:apis[1].memory('SPIRAM',0x19052,1)==bytes([63]))
        assert apis[1].memory('SPIRAM',0x19055,3)==bytes([20,0,0])
        apis[1].command('WRITE_MEM SPIRAM 102485 7')
        assert read(1,'seashells')==5 and read(1,'dialogue')==talking
        frames(125);assert read(1,'seashells')==5,'Repeated shell snapshots duplicated rewards'
        assert apis[1].memory('SPIRAM',0x19055,1)==bytes([7]),'Repeated equipment fact refilled powder'
        report['four_shell_facts_above_bit6_shared_once_without_interrupting_dialogue']=True
        report['toadstool_fact_shared_without_extra_shell_reward']=True
        report['powder_unlock_shared_once_without_refilling_spent_personal_charges']=True
        apis[1].command('WRITE_MEM SPIRAM 102485 128');frames(125)
        assert apis[1].memory('SPIRAM',0x19055,1)==bytes([128]),'Duplicate facts consumed a personal refill mushroom'
        report['duplicate_facts_preserve_personal_refill_mushroom']=True
        apis[0].command('WRITE_MEM SPIRAM 102482 255')
        until(lambda:apis[1].memory('SPIRAM',0x19052,1)==bytes([255]))
        frames(125);assert read(1,'seashells')==5 and read(1,'dialogue')==talking
        assert apis[1].memory('SPIRAM',0x19055,1)==bytes([128])
        report['tail_key_gate_real_uart_shared_without_rewards_or_dialogue_interrupt']=True
        # Link loss leaves gameplay/progress intact. A different file/player
        # later joins the same still-running world with its own name.
        press(1,4|1024|2048);until(lambda:not read(0,'link_ready'))
        assert not read(0,'link_named') and read(0,'forest_chests')&1
        for _ in range(30):
            if not read(1,'dialogue'):break
            press(1,256)
        press(1,4,2,120);press(1,32);press(1,256,2,120);ready_scene(1)
        assert read(1,'selection')==1 and not read(1,'swords')&2
        press(1,4|2048);until(lambda:all(read(i,'link_ready') and read(i,'link_named') for i in range(2)))
        until(lambda:read(1,'swords')&2 and read(1,'forest_chests')&2)
        assert name(0)==b'ZELDA\0'
        assert apis[1].memory('SRAM',sym['seashells'],3)==bytes([5,5,0])
        assert read(0,'seashells')==5
        assert apis[1].memory('SPIRAM',0x19052,6)==bytes([255,255,0,128,20,0])
        report['late_join_replays_tail_key_and_gate_into_selected_file']=True
        report['late_join_replays_all_four_shell_flags_into_selected_file']=True
        report['late_join_replays_toadstool_ownership_into_selected_file']=True
        report['late_join_grants_twenty_powder_to_new_file_preserving_old_file_charges']=True
        report['replacement_player']=True;report['disconnect_retains_progress']=True
        # Inject damaged/fragmented bytes at the RX-ring boundary, separately
        # from the real UART test above, to exercise the native packet parser.
        apis[1].command('SERIAL_SET ROUTE 0');frames(8)
        def packet(kind,payload):
            b=bytearray([0xa5,kind,*payload]);crc=0
            for v in b[1:]:
                crc^=v
                for _ in range(8):crc=((crc<<1)^7 if crc&128 else crc<<1)&255
            return b+bytes([crc])
        def receive(data):
            head=read(1,'link_rx_head');tail=read(1,'link_rx_tail')
            assert len(data)<=(tail-head-1)&31
            for b in data:write(1,'link_rx',[b],head);head=(head+1)&31
            write(1,'link_rx_head',[head])
        token=read(1,'link_token',2)
        stale=packet(3,[1,token&255,(token>>8)^1,31,0])
        receive(stale+stale);frames(4);assert not read(1,'cave_chests')&2
        bad=packet(3,[1,token&255,token>>8,31,0]);bad[-1]^=1
        pose=packet(2,[0x71,0,99,55,13|64])
        receive(bad+bytes([0xff,0])+pose);frames(5)
        assert not read(1,'cave_chests')&2 and apis[1].memory('SRAM',sym['link_peer'],5)==bytes(pose[2:7])
        fragmented=packet(2,[0x71,0,95,51,13|32])
        receive(fragmented[:4]);frames(3);assert read(1,'link_used')==4
        receive(fragmented[4:]);frames(3)
        assert apis[1].memory('SRAM',sym['link_peer'],5)==bytes(fragmented[2:7])
        receive(packet(2,[0x71,0,255,51,13]));frames(3)
        assert apis[1].memory('SRAM',sym['link_peer'],5)==bytes(fragmented[2:7])
        receive(bytes([0x55]*31));write(1,'link_overflow',[1]);frames(2)
        assert read(1,'link_rx_head')==read(1,'link_rx_tail') and not read(1,'link_used')
        def run_to(label):
            apis[1].command(f'RUN_TO {sym[label]//2}')
            for _ in range(300):
                state=apis[1].command('RUN_STATUS')
                if state['paused'] and not state['run_target_active']:return
                time.sleep(.005)
            raise TimeoutError(label)
        # Worst resync pattern: each bad packet contains another A5 at byte 1.
        # Check the real AVR consumes only one checksum attempt per frame.
        run_to('opening_prepare_begin');tail=read(1,'link_rx_tail');receive(bytes([0xa5]*24))
        run_to('opening_prepare_end');assert (read(1,'link_rx_tail')-tail)&31==8
        tail=read(1,'link_rx_tail');run_to('opening_prepare_begin');run_to('opening_prepare_end')
        assert (read(1,'link_rx_tail')-tail)&31==1,'Noise caused unbounded checksum work'
        write(1,'link_overflow',[1]);frames(2)
        # Chat must reject a previous session and out-of-order fragments;
        # duplicate terminal fragments must not display a message again.
        before=read(1,'chat_received')
        receive(packet(6,[token&255,(token>>8)^1,0x80,65,66]));frames(2)
        assert read(1,'chat_received')==before
        receive(packet(6,[token&255,token>>8,0x82,65,66]));frames(2)
        assert read(1,'chat_received')==before
        for chunk in range(7):receive(packet(6,[token&255,token>>8,0x80|chunk,65,0 if chunk==6 else 66]));frames(2)
        until(lambda:read(1,'chat_received')==7 and not read(1,'banner_build'))
        timer=read(1,'banner_time')
        receive(packet(6,[token&255,token>>8,0x86,65,0]));frames(3)
        assert read(1,'banner_time')<timer and not read(1,'banner_build')
        report['chat']['stale_reordered_duplicate_fragments']=True
        # Freeze playback as a composer would, fill all slots, and verify
        # overflow acknowledges/discards new messages without touching FIFO data.
        write(1,'chat_edit',[1])
        slot=(read(1,'chat_head')+read(1,'chat_pending'))&7
        for chunk in range(64):
            receive(packet(6,[token&255,token>>8,0xc0|chunk,90,0 if chunk==63 else 90]));frames(2)
        assert apis[1].memory('SPIRAM',0x1f880+slot*128,128)==b'Z'*127+b'\0'
        initial=read(1,'chat_pending');drops=read(1,'chat_dropped')
        for j in range(9):
            full=read(1,'chat_pending')==8
            saved=apis[1].memory('SPIRAM',0x1f880,1024) if full else None
            receive(packet(6,[token&255,token>>8,(j&3)<<6,65+j,0]));frames(2)
            if full:assert apis[1].memory('SPIRAM',0x1f880,1024)==saved
        assert read(1,'chat_pending')==8 and read(1,'chat_dropped')==drops+initial+1
        report['chat']['single_line_segments']=3
        report['chat']['queue_slots']=8;report['chat']['overflow_preserves_queue']=True
        # A peer HELLO can arrive on our own HELLO frame indefinitely.
        # Reserve that slot, then transmit the pending ACK on the next frame.
        run_to('opening_prepare_begin')
        write(1,'link_ready',[0]);write(1,'link_tick',[15]);write(1,'link_ack',[1]);write(1,'link_tx_count',[0])
        run_to('opening_prepare_end')
        assert read(1,'link_tx')==0xa5
        assert apis[1].memory('SRAM',sym['link_tx']+1,1)==b'\1' and read(1,'link_ack')==1
        run_to('opening_prepare_begin');run_to('opening_prepare_end')
        assert apis[1].memory('SRAM',sym['link_tx']+1,1)==b'\5' and not read(1,'link_ack')
        report['aligned_handshake_retries']=True
        apis[1].command('SERIAL_SET ROUTE 5');frames(125)
        until(lambda:all(read(i,'link_ready') and read(i,'link_named') for i in range(2)))
        assert name(0)==b'ZELDA\0' and name(1)==b'LINK \0'
        report['parser_recovery']=dict(stale_session=True,bad_crc=True,noise=True,fragmentation=True,invalid_pose=True,overflow=True,one_checksum_per_frame=True)
        # Rejoin while already looking at a closed chest. Reset only this
        # isolated fixture's earned fact, then reload the real original room.
        press(0,4|1024|2048);write(0,'forest_chests',[0]);write(0,'seashells',[0])
        room(0,0x70,2);room(0,0x71,3);write(0,'entity_count',[0]);write(0,'actors',[9,9,3,6,0,0]);write(0,'attack',[0]);frames(4)
        press(0,4|1024);until(lambda:read(0,'link_ready') and read(0,'forest_chests')&1);frames(10)
        assert read(0,'seashells')==1
        raw=(source/'R71.DAT').read_bytes()
        for j,cell in enumerate((208,209,228,229)):
            patch=raw[21395+j*33:21395+(j+1)*33]
            assert apis[0].memory('SPIRAM',cell*32,32)==patch[1:]
            assert apis[0].memory('SPIRAM',11520+cell,1)==patch[:1]
        bg=apis[0].memory('SPIRAM',0,10240);fb=apis[0].memory('SPIRAM',0x12000,10240)
        attrs=apis[0].memory('SRAM',sym['attributes'],320);pal=apis[0].memory('SRAM',sym['live_palette'],128)
        x0,y0=apis[0].memory('SRAM',sym['actors'],2);g=read(0,'opening_graphic');body=raw[12408+g*128:12408+(g+1)*128]
        for y in range(128):
            for x in range(160):
                c=y//8*20+x//8;b=bg[c*32+y%8*4+x%8//2];color=(b>>(0 if x&1 else 4))&15
                if x0<=x<x0+16 and y0<=y<y0+16:
                    xx=x-x0;yy=y-y0;v=(body[yy*8+xx//2]>>(0 if xx&1 else 4))&15
                    if v:color=v
                actual=(fb[y*80+x//2]>>(0 if x&1 else 4))&15
                assert pal[attrs[c]*16+actual]==pal[attrs[c]*16+color],('Remote event damaged sprite/background',x,y)
        report['remote_chest_pixels']=20480
        for i in range(2):assert not read(i,'live_error') and not read(i,'live_missed'),(i,read(i,'live_error'),read(i,'live_missed'))
        guards=[]
        for i in range(2):
            guard=apis[i].memory('SRAM',guard_start,guard_ends[i]-guard_start)
            untouched=next((j for j,v in enumerate(guard) if v!=165),len(guard));assert untouched>=64,('Chat stack guard',i,untouched)
            guards.append(untouched)
        report['stack_guard_untouched_bytes']=guards
        report['serial']=[a.command('SERIAL_STATUS') for a in apis]
        report['passed']=True;print(json.dumps(report,indent=2))
    except Exception as e:report['error']=repr(e);raise
    finally:
        (out/'results.json').write_text(json.dumps(report,indent=2))
        for api in apis:api.close()
        for p in procs:
            if p.poll() is None:p.terminate()
            p.wait(timeout=10)
        for log in logs:log.close()
        fixture.cleanup()

if __name__=='__main__':main()
