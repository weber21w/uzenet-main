"""Exercise a paused normal-screen join overlay using the existing CUzeBox.
The probe build adds only a debugger entry; it does not simulate a network join.
"""
from pathlib import Path
import json,os,socket,subprocess,time,sys
import check_emulator
from check_emulator import Api,ROOT

def main():
    d=ROOT/'build/join-hud';d.mkdir(parents=True,exist_ok=True)
    default=ROOT/'default';prefix='C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin/avr-'
    (d/'probe.S').write_text('''.text
.global JoinProbe
JoinProbe:
 mov r2,r24
 cpi r24,254
 breq 1f
 call LinkJoinProgress
 ldi r24,2
 clr r25
 call WaitVsync
 rjmp JoinProbeEnd
1: call PlayerSpritesDraw
.global JoinProbeEnd
JoinProbeEnd:
 mov r24,r2
 rjmp JoinProbe
.global JoinNameProbe
JoinNameProbe:
 call LinkJoined
 nop
.global JoinNameDone
JoinNameDone:
 ret
''')
    subprocess.run([prefix+'gcc','-mmcu=atmega644','-c',str(d/'probe.S'),'-o',str(d/'probe.o')],check=True)
    objects='uzeboxVideoEngineCore uzeboxCore uzeboxVideoEngine spiram pff diskio Gauntlet actor-probes monsters link sound 2a03 game_audio speech video-init nes-cache foreground'.split()
    subprocess.run([prefix+'gcc','-mmcu=atmega644','-Wl,--relax','-Wl,--gc-sections','-Wl,-u,JoinProbe',
        '-Wl,-T,video-memory.ld','-Wl,--section-start=.data=0x800e00',*[n+'.o' for n in objects],
        str(d/'probe.o'),'-o',str(d/'Gauntlet.elf')],cwd=default,check=True)
    subprocess.run([prefix+'objcopy','-O','binary','-R','.eeprom',str(d/'Gauntlet.elf'),str(d/'Gauntlet.bin')],check=True)
    subprocess.run([sys.executable,str(ROOT/'tools/make_support.py'),'pack',str(d/'Gauntlet.bin'),str(d/'GAUNT128.UZE'),'Gauntlet'],
        env={**os.environ,'GAUNTLET_ALLOW_OVERSIZE':'1'},check=True)
    (d/'Gauntlet.sym').write_bytes(subprocess.check_output([prefix+'nm','-n',str(d/'Gauntlet.elf')]))
    for p in default.glob('*.DAT'):
        target=d/p.name
        if not target.exists():target.hardlink_to(p.resolve())
    with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    (d/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nDisplayGameOnly=1\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
    startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    log=(d/'emulator.log').open('w');proc=subprocess.Popen([str(default/'cuzebox.exe'),str(d/'GAUNT128.UZE')],cwd=d,startupinfo=startup,stdout=log,stderr=log)
    check_emulator.OUT=d;api=None;report={'passed':False,'network_join':False}
    try:
        until=time.monotonic()+20
        while api is None:
            try:api=Api(port)
            except OSError:
                if time.monotonic()>until:raise
                time.sleep(.1)
        symbols={v[2]:int(v[0],16) for line in (d/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
        def run(label):api.command(f'RUN_TO {symbols[label]//2}');api.wait()
        def read(label,n=1):return api.memory('SRAM',symbols[label],n)
        api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('gauntlet_frame_ready')
        api.screenshot(d/'before.png')
        # Redirect one completed draw's return to the test-only paused loop.
        api.command('STEP_INTO');run('PlayerSpritesDraw')
        sp=api.command('READ_REGS')['sp']
        api.command(f'WRITE_MEM SRAM {(sp+1)&4095} '+' '.join(map(str,(symbols['JoinProbe']//2).to_bytes(2,'big'))))
        api.command('STEP_INTO');run('JoinProbe')
        palette=read('s240_pair_lut',257);inventory=read('s240_hud_map',31)
        background_palette=read('s240_lut',1024)
        cache_before=read('s240_cache',2048)
        print('DDRC',list(api.memory('IO',39,1)),'palette',list(palette[:32]),flush=True)
        world=api.memory('SPIRAM',0,131072);tick=read('monster_tick',2)
        def draw(percent):
            api.command(f'WRITE_REG R24 {percent}');api.command('STEP_INTO');run('JoinProbeEnd')
            assert read('s240_pair_lut',257)==palette
            assert read('s240_lut',1024)==background_palette
            cache_after=read('s240_cache',2048)
            for y in range(8):
                assert cache_after[y*256:y*256+104]==cache_before[y*256:y*256+104],('sprite cache',y)
            assert read('monster_tick',2)==tick
            print('probe',percent,'DDRC',list(api.memory('IO',39,1)),'frames',int.from_bytes(read('s240_frames',2),'little'),'misses',int.from_bytes(read('s240_missed'),'little'),flush=True)
            api.command('STEP_INTO');run('JoinProbe')
        for percent in (0,9,42,99,100,255):
            draw(percent);draw(percent) # Allow one scanout of the updated row.
            mapping=read('s240_hud_map',31)
            assert all(200<=v<=252 and not v%4 for v in mapping)
            assert read('s240_enabled')==b'\x01' and read('s240_busy')==b'\0'
            # RUN_TO can pause before CUzeBox presents its completed frame.
            # Frame-boundary capture is required for visual verification.
            api.frames(3);api.screenshot(d/f'join-{percent}.png');run('JoinProbe')
        assert api.memory('SPIRAM',0,131072)==world,'overlay changed world/assets'
        # Restore composition only while scanout is excluded, as the game does.
        api.command(f'WRITE_MEM SRAM {symbols["s240_busy"]&4095} 1')
        draw(254)
        assert read('s240_hud_map',31)==inventory,'inventory did not return'
        name_cases=[]
        for raw in (b'VALKYRIE7',b'ABCDEFGHIJKLM',b'ABCDEFGHIJKLMNOPQRSTUVWX',b'\xff\x01!'):
            api.command('LOAD_ROM WAIT '+(d/'GAUNT128.UZE').as_posix());run('gauntlet_frame_ready')
            api.command('STEP_INTO');run('PlayerSpritesDraw')
            sp=api.command('READ_REGS')['sp'];original=api.memory('SRAM',sp+1,2)
            api.command(f'WRITE_MEM SRAM {(sp+1)&4095} '+' '.join(map(str,(symbols['JoinNameProbe']//2).to_bytes(2,'big'))))
            api.command('STEP_INTO');run('JoinNameProbe')
            # Supply a real return to main, so this test resumes normal play.
            api.command(f'WRITE_MEM IO 93 {sp&255} {sp>>8}')
            api.command(f'WRITE_MEM SRAM {(sp+1)&4095} '+' '.join(map(str,original)))
            buf=(symbols['s240_pair_lut']+64)&4095
            api.command(f'WRITE_MEM SRAM {buf} '+' '.join(map(str,raw)))
            for reg,value in ((24,buf&255),(25,buf>>8),(22,len(raw))):api.command(f'WRITE_REG R{reg} {value}')
            api.command('STEP_INTO');run('JoinNameDone')
            assert read('join_notice')==bytes([240])
            mapping=read('s240_hud_map',31);cache=read('s240_cache',2048)
            display=''.join(chr(c) if 65<=c<=90 or 48<=c<=57 else ' ' for c in raw[:13]).ljust(13)
            if not display.strip():display='PLAYER'.ljust(13)
            fonts=api.memory('FLASH',symbols['error_font'],26*7)
            digits=api.memory('SPIRAM',130690,80)
            for i,c in enumerate(display):
                bits=[v<<2 for v in fonts[(ord(c)-65)*7:(ord(c)-64)*7]]+[0] if 'A'<=c<='Z' else list(digits[int(c)*8:int(c)*8+8]) if c.isdigit() else [0]*8
                offset=mapping[i]-96
                for y in range(8):
                    assert cache[y*256+offset:y*256+offset+4]==bytes((0,9,10,135)[(bits[y]>>shift)&3] for shift in (6,4,2,0)),('name glyph',raw,i,y)
            api.command('STEP_INTO');run('gauntlet_frame_ready')
            initial_tick=int.from_bytes(read('monster_tick',2),'little');initial_moves=int.from_bytes(read('player_moves',2),'little')
            api.command('SET_INPUT 0 128 12')
            for update in range(1,241):
                api.command('STEP_INTO');run('gauntlet_frame_ready')
                assert read('join_notice')==bytes([240-update]),('notice duration',update)
                if update<240:
                    assert read('s240_hud_map',31)==mapping,'notice overwritten by gameplay'
                    if update in (1,60,239):
                        live=read('s240_cache',2048)
                        for y in range(8):assert live[y*256+104:y*256+160]==cache[y*256+104:y*256+160]
                    if update==60:api.screenshot(d/f'name-{len(name_cases)}.png')
            assert (int.from_bytes(read('monster_tick',2),'little')-initial_tick)&65535==240
            assert int.from_bytes(read('player_moves',2),'little')>initial_moves,'input did not advance during notice'
            assert read('s240_hud_map',31)!=mapping,'inventory did not return after timeout'
            assert int.from_bytes(read('hud_health',2),'little')==int.from_bytes(read('player_health',2),'little')
            assert int.from_bytes(read('hud_treasure',2),'little')==int.from_bytes(read('player_treasure',2),'little')
            name_cases.append(dict(input_hex=raw.hex(),display=display.strip(),updates=240))
        report.update(passed=True,percentages=[0,9,42,99,100,255],world_bytes_preserved=131072,
            palette_restored=True,inventory_restored=True,simulation_paused=True,name_notices=name_cases,
            gameplay_continues_during_name=True)
    finally:
        (d/'overlay-report.json').write_text(json.dumps(report,indent=2)+'\n')
        if api:api.close()
        if proc.poll() is None:proc.terminate()
        proc.wait();log.close()
    print(json.dumps(report,indent=2))
if __name__=='__main__':main()
