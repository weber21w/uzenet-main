"""Exercise the standalone dungeon build with real BL5/SPI/video/audio."""
import ast,hashlib,json,os,re,socket,struct,subprocess,time
from build import ROOT,BUILD
from bl5_fixture import prepare
from check_network import Api

def check():
    folder=BUILD/'dungeon-preview/emulator';folder.mkdir(exist_ok=True)
    image=(ROOT/'default/dungeon-preview/GAW.UZE').read_bytes();app=(BUILD/'dungeon-preview/application.uze').read_bytes()
    prepare(folder,image=image,application=app)
    raw=json.loads((BUILD/'dungeon-preview/symbols.json').read_text())
    def sym(name):return raw[name] if name in raw else next(v for k,v in raw.items() if k.startswith(name+'.lto_priv.'))
    layout=json.loads((BUILD/'game_layout.json').read_text())
    with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
    (folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nResidentBootloader=0\nSpiRamPagesMode=3\n')
    env=dict(os.environ,SDL_AUDIODRIVER='dummy',SDL_VIDEODRIVER='dummy',SDL_RENDER_DRIVER='software');env['PATH']='C:/mingw32/bin;'+env.get('PATH','')
    api=None;result={'passed':False,'preview_rom_sha256':hashlib.sha256(image).hexdigest()}
    with (folder/'emulator.log').open('w') as log:
        proc=subprocess.Popen([str(BUILD/'network-test/emulator/cuzebox.exe'),'GAW.UZE'],cwd=folder,env=env,stdout=log,stderr=log,creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0)
        try:
            for _ in range(150):
                try:api=Api(port);break
                except OSError:assert proc.poll() is None;time.sleep(.1)
            assert api
            api.command('LOAD_ROM WAIT services.hex')
            def field(name):return api.memory(sym('game')+layout[name],1)[0]
            def write(at,data):api.command('WRITE_MEM SRAM '+str(at)+' '+' '.join(map(str,data)))
            def press(mask,n=2):api.command(f'SET_INPUT 0 {mask} {n}');api.frames(n);api.command('CLEAR_INPUT 0');api.frames(2)
            def memory(space,at,n):return b''.join(bytes(api.command(f'READ_MEM {space} {at+i} {min(256,n-i)}')['values']) for i in range(0,n,256))
            def pixels():
                mapping=memory('SRAM',sym('vram'),768);ram=memory('SRAM',sym('ram_tiles'),1920)
                base=int.from_bytes(api.memory(sym('tile_table_lo'),2),'little')
                output=bytearray(256*184)
                for y in range(184):
                    for x in range(32):
                        tile=mapping[(y//8)*32+x]
                        if tile<30:row=ram[tile*64+(y&7)*8:tile*64+(y&7)*8+8]
                        else:
                            address=base+(tile-30)*64
                            if address not in tile_cache:tile_cache[address]=memory('FLASH',address,64)
                            row=tile_cache[address][(y&7)*8:(y&7)*8+8]
                        output[y*256+x*8:y*256+x*8+8]=row
                return output
            def picture(data):
                from PIL import Image
                return Image.frombytes('RGB',(256,184),bytes(c for v in data for c in ((v&7)*255//7,((v>>3)&7)*255//7,(v>>6)*85)))
            tile_cache={}
            original=(BUILD/'game_assets.h').read_text()
            def table(name):return ast.literal_eval(re.search(name+r'\[\].*?=(\{.*?\});',original)[1].replace('{','[').replace('}',']'))
            font=table('font_tiles');atlas=table('world_tiles')
            def label(frame,x,y,text):
                for column,c in enumerate(text):
                    tile=atlas[font[ord(c)-32]]
                    for row in range(8):
                        at=(y*8+row)*256+(x+column)*8
                        assert frame[at:at+8]==bytes(tile[row*8:row*8+8]),('control label',text,c,row)
            api.frames(180)
            for _ in range(100):
                if api.memory(sym('dungeon_preview_ready'),1)==b'\1':break
                api.frames(20)
            assert api.memory(sym('dungeon_preview_ready'),1)==b'\1','first room not ready'
            assert api.memory(sym('music_status'),1)==b'\0' and field('room')==14,dict(music=list(api.memory(sym('music_status'),1)),asset=list(api.memory(sym('asset_status'),1)),room=field('room'),game=list(api.memory(sym('game'),12)),state=api.command('GET_STATE'))
            picture(pixels()).save(folder/'entry.png')
            label(pixels(),1,22,'B PREV');label(pixels(),9,22,'SELECT NEXT')
            position=api.memory(sym('game'),4);press(16,8);assert api.memory(sym('game'),4)!=position,dict(position=list(position),game=list(api.memory(sym('game')+layout['room'],18)),asset=list(api.memory(sym('asset_status'),1)))
            press(8);assert field('paused');label(pixels(),7,10,'B PREV  SELECT NEXT');position=api.memory(sym('game'),4);press(128,10);assert api.memory(sym('game'),4)==position
            press(8);assert not field('paused');press(256);assert field('attack')>0
            press(1);api.frames(20);press(4);api.frames(30) # Reset at the entrance.
            for buttons,fields in [(128,20),(16,65),(64,20),(16,45)]:press(buttons,fields)
            api.frames(30);assert field('room')==13,('entrance north route',field('room'),list(api.memory(sym('game'),4)))
            press(32,45);api.frames(30);assert field('room')==14,'entrance south return'
            # Return to entry and then inspect every streamed room via SELECT.
            write(sym('game')+layout['room'],[14]);write(sym('game')+layout['room_changed'],[1]);write(sym('game')+layout['invincible'],[4]);api.frames(20)
            info=json.loads((ROOT/'default/dungeon-preview/preview.json').read_text())
            asset_at=info['asset_file_sector']*512;header=image[asset_at:asset_at+512]
            from extract_dungeons import OUT
            source=(OUT/'LAB1.DAT').read_bytes();tiles=struct.unpack_from('<H',source,10)[0];map_at=16+tiles*64;rendered=[]
            for index in range(16):
                room=(14+index)%16;assert field('room')==room
                assert api.memory(sym('asset_status'),1)==b'\0'
                # Art inspection deliberately removes actors after separately
                # checking real controls/travel; combat has its own fixture.
                write(sym('game'),[128,255,128,255]);write(sym('game')+layout['enemies'],bytes(70));write(sym('game')+layout['enemy_state'],bytes(7));write(sym('game')+layout['health'],[24]);api.frames(2)
                offset,size,_=struct.unpack_from('<HHH',header,16+(room+1)*6)
                expected=image[asset_at+offset*512:asset_at+offset*512+size]
                actual=b''.join(bytes(api.command(f'READ_MEM SPIRAM {info["map_spi_at"]+at} {min(256,size-at)}')['values']) for at in range(0,size,256))
                assert actual==expected,('map readback',room)
                frame=pixels();rendered.append((room,picture(frame)))
                mapping=struct.unpack_from('<640H',source,map_at+room*2080)
                reference=b''.join(source[16+mapping[(y//8)*32+x]*64+(y&7)*8:16+mapping[(y//8)*32+x]*64+(y&7)*8+8] for y in range(160) for x in range(32))
                assert frame[:256*160]==reference,('linked renderer source pixels',room)
                assert api.memory(sym('music_command'),1)==bytes([0x86 if room==0 else 0x83])
                assert api.memory(sym('render_lines_count'),1)==bytes([184])
                press(4);api.frames(20)
            press(1);api.frames(20);assert field('room')==13 # B is previous room.
            assert any(api.memory(sym('game')+layout['enemies'],70)[4::10]),'No native dungeon guards'
            # Execute every captured direction/frame through the real linked
            # SPI sprite decoder/compositor and compare with original SAT art.
            write(sym('game')+layout['room'],[14]);write(sym('game')+layout['room_changed'],[1]);write(sym('game')+layout['enemies'],bytes(70));api.frames(20)
            art=json.loads((OUT/'combat-assets.json').read_text());mapping=struct.unpack_from('<640H',source,map_at+14*2080)
            background=b''.join(source[16+mapping[(y//8)*32+x]*64+(y&7)*8:16+mapping[(y//8)*32+x]*64+(y&7)*8+8] for y in range(160) for x in range(32))
            for kind in (67,71,95):
                for direction in range(4):
                    for phase in range(6 if kind==95 else 2):
                        attack=kind==95 and phase>=2;frame_phase=phase-2 if attack else phase
                        tick=frame_phase*10+1 if kind==67 else (frame_phase*4-1)&255 if kind==71 else frame_phase*16+1
                        state=3 if attack else 1 if kind==95 else 0;decision=(32,22,11,0)[frame_phase] if attack else 16 if kind==95 else 0
                        write(sym('game'),[128,255,128,255]);write(sym('game')+layout['health'],[24]);write(sym('game')+layout['invincible'],[255]);write(sym('game')+layout['tick'],[tick])
                        write(sym('game')+layout['enemies'],[136,0,112,0,kind,2 if kind==71 else 6,direction,3,decision,0]);write(sym('game')+layout['enemy_state'],[state]);api.frames(3)
                        expected=bytearray(background);poses=art if kind==67 else art['bats'] if kind==71 else art['bizarrians'];key=(direction,frame_phase,attack) if kind==95 else (direction,phase)
                        for ox,oy,pattern in poses['source_poses'][str(key)]:
                            for y in range(8):
                                for x in range(8):
                                    color=pattern[y*8+x]
                                    if color:expected[(112+oy+y)*256+136+ox+x]=art['room_palettes'][14][color]
                        frame=pixels();assert frame[:256*160]==expected,('source sprite pixels',kind,direction,phase,field('tick'))
                        if direction==3 and phase==0:picture(frame).save(folder/('guard.png' if kind==67 else 'bat.png' if kind==71 else 'bizarrian.png'))
            # Three real axe swings against a six-HP source guard. Put each
            # case at the same anchor to separate hit/HP tests from knockback.
            write(sym('game')+layout['paused'],[0]);write(sym('game')+layout['invincible'],[255])
            write(sym('game')+layout['enemies'],bytes(70));write(sym('game')+layout['enemy_state'],bytes(7))
            for hp in (6,4,2):
                write(sym('game'),[136,0,112,0]);write(sym('game')+layout['direction'],[0]);write(sym('game')+layout['attack'],[0]);write(sym('game')+layout['steps'],[0])
                write(sym('game')+layout['enemies'],[136,0,88,0,67,hp,0,0,0,0]);write(sym('game')+layout['enemy_state'],[0])
                press(256,1);api.frames(10)
                assert api.memory(sym('game')+layout['enemies']+5,1)==bytes([hp-2]),('axe damage',hp)
            assert api.memory(sym('game')+layout['enemy_state'],1)==bytes([8]),'No defeat burst'
            api.frames(20);assert api.memory(sym('game')+layout['enemy_state'],1)!=bytes([8])
            # Contact causes personal defeat, preserves the presentation delay,
            # then Start retries in the dungeon workbench.
            write(sym('game'),[136,0,112,0]);write(sym('game')+layout['health'],[4]);write(sym('game')+layout['invincible'],[0]);write(sym('game')+layout['attack'],[0])
            write(sym('game')+layout['enemies'],[136,0,112,0,67,6,0,0,0,0]);write(sym('game')+layout['enemy_state'],[0]);api.frames(3)
            assert not field('health') and field('death_timer')>80,'No dungeon contact/defeat delay'
            press(8);assert not field('health');api.frames(95);press(8);api.frames(20);assert field('health')==24 and field('room')==14,'Dungeon retry failed'
            press(4);api.frames(20);assert field('room')==15
            assert list(api.memory(sym('game')+layout['enemies'],70)[4::10])==[71,71,71,67,67,0,0],'First key room source encounter'
            flags=int.from_bytes(api.memory(sym('game')+layout['defeated'],42),'little')&~(127<<(15*7));write(sym('game')+layout['defeated'],flags.to_bytes(42,'little'))
            write(sym('game')+layout['keys'],[0]);write(sym('game')+layout['quests'],[0,0]);write(sym('game')+layout['enemies'],bytes(70));write(sym('game')+layout['enemy_state'],bytes(7))
            for slot,kind in enumerate((71,71,71,67,67)):
                write(sym('game'),[136,0,112,0]);write(sym('game')+layout['invincible'],[255]);write(sym('game')+layout['direction'],[0]);write(sym('game')+layout['attack'],[0]);write(sym('game')+layout['steps'],[0])
                # A clock holds this target at the collision-test anchor;
                # moving bat trajectories are verified separately.
                write(sym('game')+layout['enemies']+slot*10,[136,0,96 if kind==71 else 88,0,kind,2,0,0,0,255]);write(sym('game')+layout['enemy_state']+slot,[0]);press(256,1);api.frames(30)
                assert not api.memory(sym('game')+layout['enemies']+slot*10+5,1)[0],('key room kill',slot,list(api.memory(sym('game'),4)),list(api.memory(sym('game')+layout['enemies']+slot*10,10)),dict((k,field(k)) for k in ('attack','health','paused','direction','steps','enemy_state')))
                assert api.memory(sym('game')+layout['enemies']+6*10+9,1)[0]==(14 if slot==4 else 0),'Scripted key before complete clear'
            picture(pixels()).save(folder/'first-key.png');write(sym('game'),[128,0,96,0]);api.frames(4)
            assert field('keys')==1 and field('quests')&1,'Scripted key pickup'
            press(4);api.frames(20);press(1);api.frames(20)
            assert field('room')==15 and field('keys')==1 and not api.memory(sym('game')+layout['enemies']+6*10+9,1)[0],'Repeated scripted key reward'
            def inspect(room):
                for _ in range(16):
                    if field('room')==room:return
                    write(sym('game')+layout['health'],[24]);write(sym('game')+layout['invincible'],[255]);press(4);api.frames(20)
                raise AssertionError(('room inspection',room,field('room')))
            def reset_encounter(room):
                flags=int.from_bytes(api.memory(sym('game')+layout['defeated'],42),'little')&~(127<<(room*7));write(sym('game')+layout['defeated'],flags.to_bytes(42,'little'))
                write(sym('game')+layout['enemies'],bytes(70));write(sym('game')+layout['enemy_state'],bytes(7))
            def kill_target(slot,kind,hp=2):
                write(sym('game'),[136,0,112,0]);write(sym('game')+layout['health'],[24]);write(sym('game')+layout['invincible'],[255]);write(sym('game')+layout['direction'],[0]);write(sym('game')+layout['attack'],[0]);write(sym('game')+layout['steps'],[0])
                write(sym('game')+layout['enemies']+slot*10,[136,0,96 if kind==71 else 88,0,kind,hp,0,0,0,255]);write(sym('game')+layout['enemy_state']+slot,[0]);press(256,1);api.frames(30)
                assert api.memory(sym('game')+layout['enemies']+slot*10+5,1)[0]==hp-2,('dungeon axe damage',kind,slot,hp)
            for room,kinds,receipt,total in [(12,(67,67,67,71,71),2,2),(3,(95,95,95),4,3)]:
                inspect(room);assert list(api.memory(sym('game')+layout['enemies'],70)[4::10])==list(kinds)+[0]*(7-len(kinds)),('source encounter',room)
                reset_encounter(room)
                for slot,kind in enumerate(kinds):
                    kill_target(slot,kind)
                    assert api.memory(sym('game')+layout['enemies']+69,1)[0]==(14 if slot==len(kinds)-1 else 0),'Premature scripted key'
                write(sym('game'),[128,0,96,0]);api.frames(4);assert field('keys')==total and field('quests')&receipt,('key receipt',room)
                press(4);api.frames(20);press(1);api.frames(20);assert field('keys')==total and not api.memory(sym('game')+layout['enemies']+69,1)[0],'Duplicate scripted key'
            inspect(5);assert list(api.memory(sym('game')+layout['enemies'],70)[4::10])==[95,95,95,0,0,0,0]
            reset_encounter(5);write(sym('game'),[136,0,40,0]);write(sym('game')+layout['attack'],[0]);write(sym('game')+layout['steps'],[0]);press(16,20)
            assert field('room')==5 and api.memory(sym('game')+2,2)==bytes([40,0]),'Closed gate did not block'
            # A fresh type 95 cannot take axe damage during its appearance.
            write(sym('game'),[136,0,112,0]);write(sym('game')+layout['enemies'],[136,0,88,0,95,6,0,0,30,0]);write(sym('game')+layout['enemy_state'],[10]);press(256,1);api.frames(12)
            assert api.memory(sym('game')+layout['enemies']+5,1)==bytes([6]);assert api.memory(sym('game')+layout['enemy_state'],1)==bytes([10]);api.frames(20)
            for slot in range(3):
                for hp in ((6,4,2) if slot==0 else (2,)):kill_target(slot,95,hp)
                assert bool(field('quests')&8)==(slot==2),'Gate opened before full clear'
            picture(pixels()).save(folder/'gate-open.png')
            write(sym('game'),[128,255,128,255]);write(sym('game')+layout['enemies'],bytes(70));write(sym('game')+layout['enemy_state'],bytes(7));api.frames(3)
            # Independently decode the original cleared room's changed
            # metatiles. The remaining field keeps its verified base artwork.
            def mutation_pixels(room,source_room):
                from rom_machine import SmsProbe
                from extract_game import rgb332
                closed=SmsProbe.load('lab1-room-'+str(source_room));opened=SmsProbe.load('lab1-cleared-'+str(source_room));base=(opened.regs[2]&14)<<10
                mapping=struct.unpack_from('<640H',source,map_at+room*2080)
                expected=bytearray(b''.join(source[16+mapping[(y//8)*32+x]*64+(y&7)*8:16+mapping[(y//8)*32+x]*64+(y&7)*8+8] for y in range(160) for x in range(32)))
                for cell in range(160):
                    if closed.mem[0xdc00+cell]==opened.mem[0xdc00+cell]:continue
                    for dy in range(2):
                        for dx in range(2):
                            tx=(cell%16)*2+dx;ty=(cell//16)*2+dy;at=base+(ty*32+tx)*2;entry=opened.vram[at]|opened.vram[at+1]<<8
                            tile=bytes(rgb332(opened.cram[c]) for c in opened.tile(entry&511,(entry>>11)&1,entry&512,entry&1024))
                            for y in range(8):expected[(ty*8+y)*256+tx*8:(ty*8+y)*256+tx*8+8]=tile[y*8:y*8+8]
                assert pixels()[:256*160]==expected,('Cleared source artwork',source_room)
            mutation_pixels(5,164)
            write(sym('game'),[136,0,40,0]);press(16,45);api.frames(20);assert field('room')==4,'Opened gate north route'
            press(32,45);api.frames(20);assert field('room')==5 and field('quests')&8,'Opened gate return/persistence'
            # Original type-95 contact does eight damage.
            write(sym('game'),[136,0,112,0]);write(sym('game')+layout['health'],[24]);write(sym('game')+layout['invincible'],[0]);write(sym('game')+layout['attack'],[0]);write(sym('game')+layout['enemies'],[136,0,112,0,95,6,0,0,0,255]);write(sym('game')+layout['enemy_state'],[0]);api.frames(3)
            assert field('health')==16,'Type-95 body damage'
            inspect(9);assert list(api.memory(sym('game')+layout['enemies'],70)[4::10])==[67,67,71,71,71,0,0]
            reset_encounter(9);write(sym('game'),[136,0,88,0]);write(sym('game')+layout['attack'],[0]);write(sym('game')+layout['steps'],[0]);press(32,30)
            assert field('room')==9 and api.memory(sym('game')+2,2)==bytes([96,0]),'Missing bridge did not block water'
            for slot,kind in enumerate((67,67,71,71,71)):
                kill_target(slot,kind);assert bool(field('quests')&16)==(slot==4),'Bridge appeared before full clear'
            picture(pixels()).save(folder/'bridge-open.png')
            write(sym('game'),[128,255,128,255]);write(sym('game')+layout['enemies'],bytes(70));write(sym('game')+layout['enemy_state'],bytes(7));api.frames(3);mutation_pixels(9,181)
            write(sym('game'),[136,0,88,0]);write(sym('game')+layout['steps'],[0]);press(32,30)
            assert field('room')==9 and int.from_bytes(api.memory(sym('game')+2,2),'little')>=128,'Built bridge south crossing'
            press(16,30);assert field('room')==9 and int.from_bytes(api.memory(sym('game')+2,2),'little')<=96,'Built bridge north crossing'
            press(4);api.frames(20);press(1);api.frames(20);assert field('room')==9 and field('quests')&16,'Bridge revisit persistence'
            write(sym('game'),[128,255,128,255]);api.frames(3);mutation_pixels(9,181);assert field('keys')==3,'Geometry awarded a key'
            # This longer encounter test can end during a written music rest.
            # Observe successive source windows rather than requiring every
            # arbitrary tenth of a second of the track to contain a note.
            audio_windows=[]
            for _ in range(8):
                audio=api.command('AUDIO_SCOPE SOURCE 1572');audio_windows.append((audio['min'],audio['max']))
                if audio['max']>audio['min']:break
                api.frames(15)
            else:raise AssertionError(('No active music',audio_windows,field('paused'),list(api.memory(sym('music_status'),1)),list(api.memory(sym('music_command'),1))))
            from PIL import Image
            mosaic=Image.new('RGB',(256*4,184*4))
            for room,frame in rendered:mosaic.paste(frame,((room%4)*256,(room//4)*184))
            mosaic.save(folder/'rooms.png')
            from check import timing
            timing(BUILD/'dungeon-preview/dungeon.elf')
            result.update(passed=True,rooms=16,actual_movement=True,entrance_route_and_return=True,pause=True,attack_animation=True,source_pose_checks=40,guard_axe_damage_and_defeat=True,guard_contact_and_retry=True,all_three_key_rooms=True,bizarrian_damage_and_appearance=True,gate_clear_source_pixels_and_travel=True,bridge_clear_source_pixels_and_crossing=True,spi_map_readback=True,linked_renderer_source_pixels=16*256*160,control_label_pixels=True,music_and_audio=True,full_playfield_height=True,stack_gap=api.command('STACK_PROBE')['minimum_sp']+1-raw['__bss_end'])
        finally:
            (folder/'results.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
            if api:
                try:api.command('QUIT')
                except (OSError,AssertionError):pass
                api.close()
            try:proc.wait(timeout=5)
            except subprocess.TimeoutExpired:proc.kill();proc.wait()
    return result
if __name__=='__main__':check()
