"""Boot the complete title/story/game bundle through real BL5 in a private emulator."""
import json
import os
import socket
import struct
import subprocess
import time
from build import ROOT,BUILD
from bl5_fixture import prepare
from check_network import Api


def check(direct=False):
    folder=BUILD/'frontend-test';folder.mkdir(exist_ok=True);prepare(folder,frontend=True)
    with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
    (folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nResidentBootloader=0\nSpiRamPagesMode=3\n')
    symbols={name:json.loads((BUILD/name/'symbols.json').read_text()) for name in ('title','story')}
    symbols['game']={n.split('.lto_priv.')[0]:v for n,v in json.loads((BUILD/'symbols.json').read_text()).items()}
    programs={name:(BUILD/name/(name+'.bin')).read_bytes() for name in ('title','story')}
    dev=(BUILD/'gameplay.uze').read_bytes();n=struct.unpack_from('<I',dev,8)[0];programs['game']=dev[512:512+n]
    layout=json.loads((BUILD/'game_layout.json').read_text());api=None;result={'passed':False}
    with (folder/'emulator.log').open('w') as log:
        proc=subprocess.Popen([str(BUILD/'network-test/emulator/cuzebox.exe'),'services.hex'],cwd=folder,stdout=log,stderr=log,
            creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0,
            env={**os.environ,'PATH':'C:/mingw32/bin;'+os.environ.get('PATH',''),'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy','SDL_RENDER_DRIVER':'software'})
        try:
            for _ in range(150):
                try:api=Api(port);break
                except OSError:assert proc.poll() is None;time.sleep(.1)
            assert api
            def val(scene,name,n=1):return int.from_bytes(api.memory(symbols[scene][name],n),'little')
            # CUzeBox's I/O region uses data-space addresses (DDRC = 0x27).
            def dac():return api.command('READ_MEM IO 39 1')['values'][0]
            def wait(scene):
                for _ in range(160):
                    api.frames(30)
                    try:flash=bytes(api.command('READ_MEM FLASH 0 128')['values'])
                    except AssertionError as exc:
                        # CUzeBox reports FLASH size zero while BL5 has the
                        # reset-vector page erased during program replacement.
                        if 'Address out of range' not in str(exc):raise
                        time.sleep(.01);continue
                    if flash!=programs[scene][:128]:continue
                    end=len(programs[scene]);tail=bytes(api.command(f'READ_MEM FLASH {end-128} 128')['values'])
                    if tail!=programs[scene][-128:]:continue
                    if scene=='game':
                        room=api.memory(symbols['game']['game']+layout['room'],1)[0]
                        ready=val(scene,'music_status')==0 and val(scene,'asset_status')==0 and val(scene,'room_ready')==room and val(scene,'music_command')==0x84 and dac()==255
                    else:ready=val(scene,'front_ready')==1 and dac()==255
                    if ready:
                        if scene=='game':api.frames(3) # Observe released confirmation after the complete first render.
                        return
                capture('failed-'+scene)
                actual=bytes(api.command('READ_MEM FLASH 0 128')['values'])
                states={s:{n:val(s,n) for n in ('music_status','front_ready','front_screen','front_error','frontend_fs_error') if n in symbols[s]} for s in ('title','story')}
                raise AssertionError(('Overlay not ready',scene,states,actual.hex(),api.command('SD_STATUS'),api.command('GET_STATE')))
            def press(mask,frames=2):
                api.command(f'SET_INPUT 0 {mask} {frames}');api.frames(frames+3);api.command('CLEAR_INPUT 0');api.frames(3)
            def capture(name):
                from PIL import Image
                from io import BytesIO
                info=api.command('SCREENSHOT_CAPTURE');data=bytearray()
                while len(data)<info['size']:data.extend(api.command(f'SCREENSHOT_READ {len(data)} 4096')['values'])
                Image.open(BytesIO(data)).save(folder/(name+'-scanout.png'));api.command('SCREENSHOT_CLEAR')
            pixel_cache={}
            def pixels(scene,name,reference=None):
                # Decode the actual AVR tile map/table pointers, avoiding SDL's
                # paused-screen OSD and scaling. This also checks the C draw path.
                from PIL import Image
                sym=symbols[scene]
                def memory(at,n):
                    return b''.join(bytes(api.command(f'READ_MEM SRAM {at+i} {min(128,n-i)}')['values']) for i in range(0,n,128))
                base=int.from_bytes(memory(sym['tile_table_lo'],2),'little')
                mapping=memory(sym['vram'],768);height=val(scene,'overlay_height');fine=val(scene,'front_fine')
                overlay_map=b'';overlay=0
                if height:
                    overlay=int.from_bytes(memory(sym['overlay_tile_table'],2),'little')
                    overlay_map=memory(sym['overlay_vram'],height*32)
                out=bytearray(256*192)
                for y in range(192):
                    top=y<height*8;sy=y if top else y-height*8+fine
                    grid=overlay_map if top else mapping;table=overlay if top else base
                    for x in range(32):
                        at=table+grid[(sy>>3)*32+x]*64;key=(scene,at)
                        if key not in pixel_cache:pixel_cache[key]=bytes(api.command(f'READ_MEM FLASH {at} 64')['values'])
                        tile=pixel_cache[key];row=sy&7
                        out[y*256+x*8:y*256+x*8+8]=tile[row*8:row*8+8]
                rgb=bytes(c for v in out for c in ((v&7)*255//7,((v>>3)&7)*255//7,(v>>6)*85))
                Image.frombytes('RGB',(256,192),rgb).save(folder/(name+'.png'))
                if reference:
                    from extract_game import rgb332
                    source=Image.open(reference).convert('RGB');expected=bytes(rgb332((r//85)|((g//85)<<2)|((b//85)<<4)) for r,g,b in source.get_flattened_data())
                    rows=range(96) if scene=='story' else [y for y in range(192) if y//8 not in (9,23)]
                    for y in rows:assert out[y*256:y*256+256]==expected[y*256:y*256+256],(name,'source artwork row',y)
                if scene=='story':
                    scroll=val(scene,'front_scroll',2);assert fine==scroll&7
                    font=(BUILD/'frontend/font.bin').read_bytes()
                    rom=(ROOT/'assets/Golden Axe Warrior (1991)(Sega).bin').read_bytes();start=rom.index(b' IN ANCIENT TIMES')
                    lines=rom[start:rom.index(0,start)].rstrip(b'\xff').split(b'\xff')
                    for y in range(96,192):
                        sy=y-96+scroll-104
                        for x in range(256):
                            line=sy//16;column=x//8-1;value=0
                            if sy>=0 and sy%16<8 and line<len(lines) and 0<=column<len(lines[line]):
                                char=lines[line][column];value=font[(char-32)*64+(sy%16)*8+(x&7)]
                            assert out[y*256+x]==value,(name,'caption pixel',scroll,x,y)
            def seek_scroll(scroll):
                address=symbols['story']['front_scroll'];before=scroll-1
                api.command(f'WRITE_MEM SRAM {address} {before&255} {before>>8}')
                for _ in range(80):
                    api.frames(1)
                    if (val('story','front_scroll',2)==scroll and val('story','front_fine')==scroll&7
                            and val('story','front_line')==scroll>>4):break
                else:raise AssertionError(('scroll did not update',scroll))
                for _ in range(80):
                    if dac()==255:break
                    api.frames(1)
                else:raise AssertionError('Illustration fade did not complete')
                # The host may drop alternate display frames under CPU load.
                # Two AVR fields publish this state to at least one scanout,
                # while staying within the six-field text-scroll cadence.
                api.frames(2)
            # Genuine browser boot, not a direct application shortcut.
            api.command('LOAD_ROM WAIT '+('services.hex' if direct else 'bootloader.hex'));api.command('WRITE_MEM EEPROM 0 0 0')
            api.command('WRITE_MEM SPIRAM 131068 0 0 0 0')
            api.frames(180)
            if not direct:press(256,3)
            wait('story');assert val('story','front_screen')==3
            capture('story-first');pixels('story','story-first',BUILD/'frontend/story-119.png');result['cold_boot_story']=True
            for fine in range(8):
                seek_scroll(200+fine);pixels('story','fine-'+str(fine),BUILD/'frontend/story-119.png')
                if fine in (0,1):capture('fine-'+str(fine))
            from PIL import Image
            a=Image.open(folder/'fine-0-scanout.png');b=Image.open(folder/'fine-1-scanout.png')
            assert a.crop((20,141,610,195)).tobytes()==b.crop((20,140,610,194)).tobytes(),'AVR scanout did not scroll by one pixel'
            assert a.crop((20,22,610,114)).tobytes()==b.crop((20,22,610,114)).tobytes(),'Artwork moved with text'
            result['smooth_scroll_all_phases']=True;result['avr_scanout_scroll']=True
            # The picture change fades without pausing PSG publication.
            seek_scroll(255);levels=[];fade_music=[]
            for _ in range(80):
                api.frames(1);level=dac();levels.append(level)
                if level!=255:fade_music.append(val('story','music_at',4))
            assert 0 in levels and 255 in levels and len(set(levels))==12,levels
            assert len(set(fade_music))>1,'Music stopped during the fade'
            result['native_fades_music_continues']=True
            # Inspect all three source illustrations and the end of the story.
            # Timer logic still advances the injected line through the real renderer.
            for line in (4,26,47,56):
                seek_scroll(line*16);capture('story-'+str(line))
                frame=119 if line<24 else 1799 if line<45 else 4799
                pixels('story','story-'+str(line),BUILD/f'frontend/story-{frame}.png')
            # A clipped recording must silence active voices at EOF rather
            # than sustaining its final register state through a transition.
            psg_layout=json.loads((BUILD/'frontend_layout.json').read_text())
            api.command(f"WRITE_MEM SRAM {symbols['story']['music']+psg_layout['psg_attenuation']} 0 0 0 0")
            end=val('story','music_end',4)
            api.command(f"WRITE_MEM SRAM {symbols['story']['music_at']} "+' '.join(map(str,end.to_bytes(4,'little'))))
            api.command(f"WRITE_MEM SRAM {symbols['story']['music_wait']} 0");api.frames(5)
            assert not any(api.memory(symbols['story']['sms_amp'],3)) and not val('story','sms_noise_amp')
            result['finite_intro_audio_silenced']=True
            api.command(f"WRITE_MEM SRAM {symbols['story']['front_scroll']} 231 3");api.frames(6)
            wait('title');api.frames(10);result['story_natural_end']=True
            press(4);wait('story');api.frames(8)
            seek_scroll(255)
            for _ in range(20):
                api.frames(1)
                if dac()!=255:break
            else:raise AssertionError('No illustration fade started')
            press(256,1);wait('title');api.frames(10);capture('title')
            result['single_field_skip_during_fade']=True
            pixels('title','title',BUILD/'frontend/title.png')
            assert val('title','front_screen')==1 and not val('title','front_error')
            result['story_skip_title']=True
            front_size=int.from_bytes((BUILD/'FRONTMUS.DAT').read_bytes()[8:12],'little')
            front_data=(BUILD/'FRONTMUS.DAT').read_bytes()[512:512+front_size]
            actual_front=bytearray()
            for at in range(0,front_size,128):actual_front.extend(api.command(f'READ_MEM SPIRAM {at} {min(128,front_size-at)}')['values'])
            assert actual_front==front_data
            # Solo -> unavailable Continue skipped -> held confirm starts once.
            press(256);assert val('title','front_screen')==2 and val('title','front_menu')==1
            api.command('SET_INPUT 0 256 1000');wait('game');api.frames(5)
            assert not api.memory(symbols['game']['game']+layout['attack'],1)[0],'Held title confirm leaked into axe'
            api.command('CLEAR_INPUT 0')
            # Measure live gameplay after BL5 releases its scratch RAM/stack.
            api.command('STACK_PROBE CLEAR');api.frames(60)
            assert api.memory(symbols['game']['game']+layout['title'],1)==b'\0'
            assert api.memory(symbols['game']['game']+layout['room'],1)==b'\3',list(api.memory(symbols['game']['game'],layout['size']))
            assert not api.memory(symbols['game']['game']+layout['attack'],1)[0],'Held title confirm leaked into axe'
            payload=(BUILD/'GAWMUS.DAT').read_bytes();size=int.from_bytes(payload[8:12],'little')
            actual=bytearray()
            for at in range(0,size,128):actual.extend(api.command(f'READ_MEM SPIRAM {at} {min(128,size-at)}')['values'])
            assert actual==payload[512:512+size],'Gameplay did not replace the disposable front-end bank'
            result['solo_start_spi_reclaimed']=True;capture('gameplay')
            gap=api.command('STACK_PROBE')['minimum_sp']+1-symbols['game']['__bss_end']
            assert gap>=128;result['gameplay_stack_gap']=gap
            # A current-format checkpoint, with no legacy migration path.
            import binascii
            stats=19|(7<<5)|(1<<10)|(1<<11)
            checkpoint=bytearray(60);checkpoint[:7]=bytes([21,stats&255,stats>>8,47,3,52,18])
            checkpoint[7:13]=(0x7fffffffff).to_bytes(6,'little')
            checkpoint[30]=64;checkpoint[29]=32;checkpoint[31]=128;checkpoint[33]=1 # Includes final flag 160: room 41, slot 3.
            checkpoint[58:60]=binascii.crc_hqx(checkpoint[:58],65535).to_bytes(2,'little')
            eeprom=bytearray([255]*2048);eeprom[:32]=bytes([0x5a,0x55,1,32,1,1]+[0]*26)
            eeprom[32:64]=bytes([0x41,0x47])+checkpoint[:30]
            eeprom[64:96]=bytes([0x42,0x47])+checkpoint[30:]
            for at in range(0,2048,128):api.command(f'WRITE_MEM EEPROM {at} '+' '.join(map(str,eeprom[at:at+128])))
            # Return to original title through the live game's menu and BL5.
            press(8);press(4);press(256);wait('title');api.frames(8)
            assert val('title','front_screen')==1 and val('title','front_has_save')==1
            result['return_original_title']=True
            press(256);assert val('title','front_menu')==0
            press(64);assert val('title','front_menu')==2
            press(128);assert val('title','front_menu')==0
            press(256);wait('game')
            assert api.memory(symbols['game']['game']+layout['room'],1)==b'\2'
            assert api.memory(symbols['game']['game']+layout['health'],1)==b'\x13'
            assert api.memory(symbols['game']['game']+layout['visited'],6)==b'\xff'*4+b'\x7f\x00'
            assert api.memory(symbols['game']['game']+layout['defeated']+29,1)==b'\x04'
            assert api.memory(symbols['game']['game']+layout['defeated']+32,1)==b'\x01'
            assert api.memory(symbols['game']['game']+layout['defeated']+34,1)==b'\x08'
            assert api.memory(symbols['game']['game']+layout['defeated']+36,1)==b'\x04'
            assert api.memory(symbols['game']['game']+layout['mana'],1)==b'\7'
            result['continue_checkpoint_current_format']=True
            press(8);press(4);press(256);wait('title');api.frames(8)
            # UzeNet is selected on the artwork, not by an injected game flag.
            press(32);assert val('title','front_menu')==1
            press(256);press(256);wait('game')
            assert val('game','net_phase')!=0,'UzeNet choice was not handed to gameplay'
            result['uzenet_title_choice']=True
            assert bytes(api.command('READ_MEM FLASH 61442 4')['values'])==b'\xb0\x07\x10\xad'
            result.update(passed=True,bootloader_preserved=True,gameplay_spi_bytes=size,frontend_spi_bytes=front_size)
        finally:
            (folder/'results.json').write_text(json.dumps(result,indent=2));print(json.dumps(result,indent=2),flush=True)
            if api:
                try:api.command('QUIT')
                except (OSError,AssertionError):pass
                api.close()
            try:proc.wait(timeout=5)
            except subprocess.TimeoutExpired:proc.kill();proc.wait()


if __name__=='__main__':check()
