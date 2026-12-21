"""Exercise actual AVR BL5 FAT calls, SD sectors and SPI RAM in private CUzeBox."""
import json
import os
import subprocess
import time
import wave
import argparse
import struct
from build import ROOT,BUILD,MUSIC_FILE_OFFSET
from check_network import Api
from bl5_fixture import prepare

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--bundle-only',action='store_true',help='Verify packaging and BL5 boot without re-recording audio')
    parser.add_argument('--assets-only',action='store_true',help='Verify SD music/assets without replaying the intro or recording audio')
    args=parser.parse_args()
    if args.bundle_only:
        from check_frontend import check
        check()
    emulator=BUILD/'network-test/emulator/cuzebox.exe'
    if not emulator.exists():raise SystemExit('Run tools/build_network_test.py first')
    folder=BUILD/'storage-test';folder.mkdir(parents=True,exist_ok=True)
    image=(ROOT/'default/GAW.UZE').read_bytes()
    (folder/'GAW.UZE').write_bytes(image)
    source=image[MUSIC_FILE_OFFSET:]
    prepare(folder)
    (folder/'config.cfg').write_text('Version=1\nApiServer=1\nApiServerPort=28749\nFrameRateLimiter=0\nResidentBootloader=0\nSpiRamPagesMode=3\n')
    symbols={n.split('.lto_priv.')[0]:v for n,v in json.loads((BUILD/'symbols.json').read_text()).items()}
    layout=json.loads((BUILD/'game_layout.json').read_text())
    api=None
    with (folder/'emulator.log').open('w') as log:
        proc=subprocess.Popen([str(emulator),'GAW.UZE'],cwd=folder,stdout=log,stderr=log,
            creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0,
            env={**os.environ,'PATH':'C:/mingw32/bin;'+os.environ.get('PATH',''),'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy','SDL_RENDER_DRIVER':'software'})
        try:
            for _ in range(150):
                try:api=Api(28749);break
                except OSError:
                    assert proc.poll() is None,'emulator exited';time.sleep(.1)
            assert api
            def load(with_bl5=True):
                api.command('LOAD_ROM WAIT '+('services.hex' if with_bl5 else 'application.hex'))
                if with_bl5:api.command('WRITE_MEM SPIRAM 131068 71 70 16 239')
                for _ in range(40):
                    api.frames(60)
                    if value('music_command')==0x81:break
                else:raise AssertionError('Music startup did not finish')
            def value(name):return api.memory(symbols[name],1)[0]
            load()
            assert value('music_status')==0,('load',value('music_status'),api.command('GET_STATE'))
            assert value('music_command')==0x81,'Title music'
            size=int.from_bytes(source[8:12],'little')
            actual=bytearray()
            for at in range(0,size,128):
                actual.extend(api.command(f'READ_MEM SPIRAM {at} {min(128,size-at)}')['values'])
            assert actual==source[512:512+size],'SPI RAM differs from SD payload'
            for _ in range(2):
                api.command('SET_INPUT 0 256 1');api.frames(4)
            for _ in range(60):
                api.frames(2)
                if value('room_ready')==3 and value('asset_status')==0:break
            else:raise AssertionError(('Initial assets not ready',value('asset_status')))
            api.frames(10)
            assert api.memory(symbols['game']+layout['title'],1)==b'\0'
            assert value('music_command')==0x84,'Starting ruins music'
            before=int.from_bytes(api.memory(symbols['music_at'],4),'little')
            tick=value('sms_audio_ticks');game_tick=api.memory(symbols['game']+layout['tick'],1)[0];api.frames(60)
            after=int.from_bytes(api.memory(symbols['music_at'],4),'little')
            assert after!=before and (value('sms_audio_ticks')-tick)&255==60
            assert 58<=((api.memory(symbols['game']+layout['tick'],1)[0]-game_tick)&255)<=62
            assert value('sms_out_of_range')==0
            # Exercise all maps through the actual AVR loader. The same music
            # bank must survive every seek, including both tile windows.
            asset_bank=(BUILD/'GAWAST.DAT').read_bytes()
            records=[struct.unpack_from('<HHH',asset_bank,16+i*6) for i in range(3+asset_bank[8])]
            sprite_at=(size+31)&~31;map_at=sprite_at+records[0][1]
            def ram(at,n):
                return b''.join(bytes(api.command(f'READ_MEM SPIRAM {at+i} {min(128,n-i)}')['values']) for i in range(0,n,128))
            for _ in range(20):
                if value('asset_status')==0:break
                api.frames(10)
            assert value('asset_status')==0,('assets',value('asset_status'))
            off,n,_=records[0];assert ram(sprite_at,n)==asset_bank[off*512:off*512+n]
            off,n,_=records[-2];assert ram(110000,n)==asset_bank[off*512:off*512+n]
            off,n,_=records[-1];assert ram(100000,n)==asset_bank[off*512:off*512+n]
            saved=api.memory(symbols['game'],layout['size'])
            maximum=0;audio_during_load=False
            for room,(off,n,_) in enumerate(records[1:-2]):
                fixture=bytearray(saved);fixture[:4]=bytes([136,0,112,0])
                fixture[layout['enemies']:layout['enemies']+70]=bytes(70)
                fixture[layout['projectiles']:layout['projectiles']+4*layout['projectile_size']]=bytes(4*layout['projectile_size'])
                fixture[layout['room']]=room;fixture[layout['room_changed']]=1;fixture[layout['invincible']]=255
                for at in range(0,len(fixture),128):api.command(f"WRITE_MEM SRAM {symbols['game']+at} "+' '.join(map(str,fixture[at:at+128])))
                loading_audio=None
                for fields in range(1,121):
                    api.frames(1)
                    if value('room_ready')==room and value('asset_status')==0:break
                    if value('room_ready')==255:
                        current=int.from_bytes(api.memory(symbols['music_at'],4),'little')
                        if loading_audio is not None and current!=loading_audio:audio_during_load=True
                        loading_audio=current
                else:raise AssertionError(('Room did not load',room,value('asset_status')))
                maximum=max(maximum,fields)
                assert ram(map_at,n)==asset_bank[off*512:off*512+n],('SD map',room)
                api.frames(2)
            assert ram(0,size)==source[512:512+size],'Room loading damaged resident music'
            assert audio_during_load,'Music did not advance during an in-progress SD load'
            # Corrupt one uncached room, verify the error stops the actor, then
            # restore the file and retry without a reset or music reload.
            bad=bytearray(image);asset_sector=__import__('re').search(r'ASSET_FILE_SECTOR (\d+)',(BUILD/'bundle_layout.h').read_text())[1]
            bad[(int(asset_sector)+records[1][0])*512+20]^=1
            (folder/'GAW.UZE').write_bytes(bad)
            api.command(f"WRITE_MEM SRAM {symbols['game']+layout['room']} 0")
            api.command(f"WRITE_MEM SRAM {symbols['game']+layout['room_changed']} 1")
            api.frames(60);assert value('asset_status')==5,'Corrupt room was accepted'
            position=api.memory(symbols['game'],4);tick=api.memory(symbols['game']+layout['tick'],1)
            api.command('SET_INPUT 0 128 20');api.frames(20);api.command('CLEAR_INPUT 0');api.frames(2)
            assert api.memory(symbols['game'],4)==position and api.memory(symbols['game']+layout['tick'],1)==tick,'Invisible battle advanced on bad media'
            (folder/'GAW.UZE').write_bytes(image)
            api.command('SET_INPUT 0 256 1');api.frames(1);api.command('CLEAR_INPUT 0');api.frames(180)
            assert value('asset_status')==0 and value('room_ready')==0,'Room retry failed'
            assert ram(0,size)==source[512:512+size],'Retry damaged resident music'
            # Force each resident-bank failure independently. Readiness must wait
            # for sprites, collision AND metadata to pass CRC/readback.
            for record,destination,label in ((records[-2],110000,'collision'),(records[-1],100000,'metadata')):
                bad=bytearray(image);off,n,_=record
                bad[(int(asset_sector)+off)*512+20]^=1
                (folder/'GAW.UZE').write_bytes(bad)
                api.command(f"WRITE_MEM SRAM {symbols['sprites_ready']} 0")
                api.command(f"WRITE_MEM SRAM {symbols['room_ready']} 255")
                api.command(f"WRITE_MEM SRAM {symbols['game']+layout['room_changed']} 1")
                # Larger resident metadata needs more time than the old fixed
                # 60-field assumption. Wait for completion, never fake readiness.
                for cold_fields in range(240):
                    api.frames(1)
                    if value('asset_status') or value('sprites_ready'):break
                assert value('asset_status')==5 and value('sprites_ready')==0,(label,value('asset_status'),value('sprites_ready'),value('room_ready'))
                position=api.memory(symbols['game'],4);tick=api.memory(symbols['game']+layout['tick'],1)
                api.command('SET_INPUT 0 128 20');api.frames(20);api.command('CLEAR_INPUT 0');api.frames(2)
                assert api.memory(symbols['game'],4)==position and api.memory(symbols['game']+layout['tick'],1)==tick,f'Battle advanced with invalid {label} data'
                (folder/'GAW.UZE').write_bytes(image)
                api.command('SET_INPUT 0 256 1');api.frames(1);api.command('CLEAR_INPUT 0');api.frames(180)
                assert value('asset_status')==0 and value('sprites_ready')==1 and value('room_ready')==0
                assert ram(destination,n)==asset_bank[off*512:off*512+n]
                assert ram(0,size)==source[512:512+size]
                print(f'PASS corrupt resident {label} bank rejected, battle frozen, repaired bank retried without reset')
            for at in range(0,len(saved),128):api.command(f"WRITE_MEM SRAM {symbols['game']+at} "+' '.join(map(str,saved[at:at+128])))
            api.frames(20)
            print(f'PASS BL5 sprite/collision banks and {len(records)-3} streamed maps, live music during loads, corrupt-room freeze/retry; max cached room load {maximum} fields')
            # Capture actual AVR PWM synthesis, not a host re-synthesis.
            # A short room transition fixture exercises all live area cues.
            for room,command,name in ([] if args.bundle_only or args.assets_only else [(1,0x82,'outdoors'),(6,0x87,'interior'),(3,0x84,'ruins')]):
                api.command(f"WRITE_MEM SRAM {symbols['game']+layout['room']} {room}")
                pcm=bytearray();rate=0
                for chunk in range(40):
                    api.command(f"WRITE_MEM SRAM {symbols['game']+layout['invincible']} 255")
                    if chunk%10==2:api.command('SET_INPUT 0 256 1')
                    api.frames(6)
                    # Six 262-line fields. SOURCE returns the newest samples,
                    # so requesting its whole ring would repeat old audio.
                    capture=api.command('AUDIO_SCOPE SOURCE 1572');rate=capture['rate'];pcm.extend(capture['samples'])
                assert value('music_command')==command,(name,'wrong area music')
                assert len(set(pcm))>8,(name,'flat audio')
                with wave.open(str(folder/f'{name}.wav'),'wb') as wav:
                    wav.setnchannels(1);wav.setsampwidth(1);wav.setframerate(rate);wav.writeframes(pcm)
            if not (args.bundle_only or args.assets_only):
                preview=bytearray()
                for name in ('outdoors','interior','ruins'):
                    with wave.open(str(folder/f'{name}.wav'),'rb') as wav:
                        preview.extend(wav.readframes(wav.getnframes()))
                with wave.open(str(folder/'audio-preview.wav'),'wb') as wav:
                    wav.setnchannels(1);wav.setsampwidth(1);wav.setframerate(rate);wav.writeframes(preview)
            if not (args.bundle_only or args.assets_only):
                api.command(f"WRITE_MEM SRAM {symbols['game']+layout['health']} 0")
                api.frames(60);assert value('music_command')==0x8a,'Death music'
                death=api.command('AUDIO_SCOPE SOURCE 1572')
                assert death['max']>death['min'],'Death screen muted music'
            api.command('SCREENSHOT '+str(folder/'title-or-game.bmp'))
            # Change only the private SD copy, then remount from reset.
            bad=bytearray(image);bad[MUSIC_FILE_OFFSET+600]^=1;(folder/'GAW.UZE').write_bytes(bad)
            load();assert value('music_status')==5,('corrupt',value('music_status'))
            api.command('LOAD_ROM WAIT services.hex') # releases the emulated SD file handle
            (folder/'GAW.UZE').unlink()
            load();assert value('music_status')==3,('missing file',value('music_status'))
            (folder/'GAW.UZE').write_bytes(image)
            load(False);assert value('music_status')==1,('no BL5',value('music_status'))
            api.command('SET_INPUT 0 256 1');api.frames(4)
            assert api.memory(symbols['game']+layout['title'],1)==b'\2','single-field title input without music'
            print(f'PASS genuine BL5 SD->SPI RAM: {size} bytes verified, live playback, corrupt media and missing BL5')
        finally:
            if api:
                try:api.command('QUIT')
                except (OSError,AssertionError):pass
                api.close()
            try:proc.wait(timeout=5)
            except subprocess.TimeoutExpired:proc.kill();proc.wait()

if __name__=='__main__':main()
