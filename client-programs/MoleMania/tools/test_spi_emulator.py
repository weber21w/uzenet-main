#!/usr/bin/env python3
"""Verify the SPI backend in a private hidden CUzeBox instance."""
from pathlib import Path
import argparse
import json
import hashlib
import os
import re
import shutil
import socket
import struct
import subprocess
import time
from spi_emulator_api import Api
from build_spi_assets import collect
from PIL import Image

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/spi-emulator'


def main(emulator=None,fault=None,room10_only=False,room11_only=False,output=None,quest_interactions_only=False,room12_only=False,room13_only=False,room14_only=False,room15_only=False,tutorial_signs_only=False,boss_only=False,vs_only=False,headless=False,vs_unaligned=False):
    global OUT
    if output:OUT=Path(output).resolve()
    OUT.mkdir(parents=True,exist_ok=True)
    emulator=Path(emulator or os.environ.get('CUEX_EMULATOR') or 'C:/uzebox-master/demos/SpiRamTiles/default/cuzebox.exe')
    rom=OUT/'MOLEMANI.UZE'
    shutil.copy2(ROOT/'default/spi/MOLEMANI.UZE',rom)
    if fault=='corrupt':
        data=bytearray(rom.read_bytes());data[61980+100]^=1;rom.write_bytes(data)
    symbols={}
    for line in (ROOT/'default/spi/MoleMania.sym').read_text().splitlines():
        fields=line.split()
        if len(fields)!=3:continue
        name=fields[2]
        name=re.sub(r'\.lto_priv\.\d+$','',name)
        symbols[name]=int(fields[0],16)&65535
    with socket.socket() as probe:
        probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
    pages=1 if fault=='no-spi' else 3
    (OUT/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=1\nSpiRamPagesMode={pages}\nAudioMasterVolume=0\n')
    if headless:
        # CUEX's game-only crop cuts two raw pixels from this mode's left edge.
        # Keep the full raster for the pixel oracle; double-scan duplicates rows.
        config=(OUT/'config.cfg').read_text().replace('DisplayGameOnly=1','DisplayGameOnly=0')
        (OUT/'config.cfg').write_text(config)
    startup=None
    if os.name=='nt':
        startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    api=None
    report=dict(passed=False,port=port,rom=str(rom),rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest())
    report['emulator']=dict(path=str(emulator.resolve()),sha256=hashlib.sha256(emulator.read_bytes()).hexdigest(),headless=headless)
    with (OUT/'emulator.log').open('w') as log:
        command=[str(emulator),'--headless','--paused','--api-port',str(port)] if headless else [str(emulator),str(rom)]
        env=dict(os.environ,SDL_VIDEODRIVER='invalid-headless-test',SDL_AUDIODRIVER='invalid-headless-test') if headless else None
        proc=subprocess.Popen(command,cwd=OUT,startupinfo=startup,stdout=log,stderr=log,env=env,
            creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' and headless else 0)
        try:
            end=time.monotonic()+30
            while time.monotonic()<end:
                try:api=Api(port);break
                except (OSError,ValueError):
                    if proc.poll() is not None:raise RuntimeError(f'emulator exited {proc.returncode}')
                    time.sleep(.2)
            if api is None:raise RuntimeError('emulator API unavailable')
            report['hello']=api.hello
            print('Connected:',api.hello,flush=True)
            api.command('LOAD_ROM WAIT '+rom.as_posix())
            # Recording disables CUzeBox's host-load frame dropping. Debugger
            # pauses otherwise make its GUI buffer intermittently blank even
            # when the AVR scanout and preparation counters are correct.
            def read(name,size=1):return int.from_bytes(api.memory('SRAM',symbols[name],size),'little')
            def write(name,value,size=1):
                api.command(f'WRITE_MEM SRAM {symbols[name]} '+' '.join(str(v) for v in value.to_bytes(size,'little')))
            if fault:
                for _ in range(16):
                    api.frames(120)
                    if read('live_error'):break
                code=read('live_error');assert code==(9 if fault=='corrupt' else 2),code
                api.frames(6)
                path=OUT/(fault+'.bmp');api.screenshot(path)
                shot=Image.open(path).convert('RGB');shot.save(path.with_suffix('.png'))
                white=sum(p==(255,255,255) for p in shot.get_flattened_data())
                assert white>200,('diagnostic invisible',white)
                report.update(passed=True,fault=fault,error=code,white_pixels=white)
                print('PASS flash diagnostic:',report,flush=True)
                api.command('QUIT');return
            def run_to(name,timeout=30):
                api.command(f'RUN_TO {symbols[name]//2}')
                end=time.monotonic()+timeout
                while time.monotonic()<end:
                    status=api.command('RUN_STATUS')
                    if status['paused'] and not status['run_target_active']:
                        return api.command('READ_REGS')['cycle']
                    time.sleep(.005)
                raise TimeoutError(name)
            def settle(n=3):
                run_to('mole_prepare_begin')
                for _ in range(n):
                    run_to('mole_prepare_end');run_to('mole_prepare_begin')
                assert not read('live_error'),read('live_error')
            arrays,scenes=collect()
            art=arrays['packed_sprite_tiles']+sum(json.loads((ROOT/'data/vs_assets.json').read_text())['sprites'],[])
            pictures=[]
            def picture(label):
                settle()
                # Capture the state consumed by this scanout, then finish its
                # field so CUzeBox publishes a complete GUI pixel buffer.
                run_to('live_render')
                assert not read('live_busy'), {k:read(k) for k in ('live_busy','live_enabled','live_missed','live_count','live_peak','live_error')}
                scene=read('scene_id');visible=read('visible')
                ids=api.memory('SPIRAM',0xdd00 if read('live_framebuffer')==0x20 else 0x1dd00,360)
                desc=api.memory('SRAM',symbols['mole_sprites'],128)
                bank=arrays[scenes[scene-1][2]]
                expected=bytearray(23040)
                for cell,tile in enumerate(ids):
                    for y in range(8):
                        at=(cell//20*8+y)*160+cell%20*8
                        expected[at:at+8]=bytes(bank[tile*64+y*8:tile*64+y*8+8])
                if visible:
                    for i in range(32):
                        sx,sy,t,flags=desc[i*4:i*4+4]
                        if sx>248:sx-=256
                        if sy>248:sy-=256
                        for yy in range(8):
                            for xx in range(8):
                                x,y=sx+xx,sy+yy
                                if 0<=x<160 and 0<=y<144:
                                    color=art[t*64+(7-yy if flags&2 else yy)*8+(7-xx if flags&1 else xx)]
                                    if color:expected[y*160+x]=color
                api.frames(1)
                path=OUT/(label+'.bmp');api.screenshot(path)
                source=Image.open(path).convert('RGB')
                assert source.size in ((640,280),(640,560)),('unsupported scanout geometry',source.size)
                yscale=source.height//280
                actual=[source.getpixel((8+int((x+.5)*624/160),(41+y)*yscale)) for y in range(144) for x in range(160)]
                desired=[((v&7)*255//7,((v>>3)&7)*255//7,(v>>6)*85) for v in expected]
                errors=sum(a!=b for a,b in zip(actual,desired))
                image=Image.new('RGB',(160,144));image.putdata(actual)
                image.resize((640,576),Image.Resampling.NEAREST).save(path.with_suffix('.png'))
                if errors:
                    image.putdata(desired);image.save(OUT/(label+'-expected.png'))
                    print('Capture mismatch state',api.command('READ_REGS'),{n:read(n) for n in ('live_enabled','live_busy','live_error','live_missed','live_frames')},'colors',len(set(actual)),'fb',list(api.memory('SPIRAM',0x12000,16)),flush=True)
                assert errors==0,(label,scene,errors)
                pictures.append(dict(name=label,pixels=23040,scene=scene))
                print(label,': 23040 actual scanout pixels verified; missed',read('live_missed'),flush=True)
            def press(mask,frames=2,wait=35):
                api.command(f'SET_INPUT 0 {mask} 1000000')
                settle(frames+2)
                api.command('CLEAR_INPUT 0');settle(wait)
            def seed_room(room):
                settle()
                write('screen',3,2);write('current_room',room);write('player_health',0)
                write('player_action',6,2);write('action_tick',53)
                run_to('mole_prepare_end')
                if room in (9,10,11,12):
                    actors=api.memory('SRAM',symbols['mole_sprites'],128)
                    assert all(actors[i*4]<160 for i in (8,12,16))
                    assert (actors[20*4]<160 if room==12 else actors[20*4]>=160) and actors[28*4]>=160
                settle(5)
                assert read('current_room')==room and read('player_health')==4
            def timing(label,count):
                settle();rows=[]
                def sample():
                    regs,missed,frame=api.commands(['READ_REGS',
                        f"READ_MEM SRAM {symbols['live_missed']} 1",
                        f"READ_MEM SRAM {symbols['live_frames']} 2"])
                    return regs['cycle'],missed['values'][0],int.from_bytes(bytes(frame['values']),'little')
                for _ in range(count):
                    begin,missed,frame=sample()
                    end=run_to('mole_prepare_end');run_to('mole_prepare_begin')
                    _,after_missed,after_frame=sample()
                    physical=(after_frame-frame)&65535
                    rows.append(dict(cycles=(end-begin)&0xffffffff,physical_frames=physical,missed=(after_missed-missed)&255))
                if not all(r['physical_frames']==1 and not r['missed'] for r in rows):
                    report['failed_timing']=dict(label=label,rows=rows)
                    raise AssertionError((label,rows))
                print(label,': worst preparation',max(r['cycles'] for r in rows),'cycles, no missed frames',flush=True)
                return dict(label=label,frames=count,worst_cycles=max(r['cycles'] for r in rows))
            # Asset validation time grows with the package. Wait for the
            # actual game-loop entry, as the paired AVR fixture does, instead
            # of spending the old fixed 1,440-frame budget on ROM loading.
            report['boot_cycles']=run_to('mole_prepare_begin',60)
            if not headless:
                api.command('EMU_SET video_dump_reset_first 0')
                api.command('EMU_SET video_dump_file verification.avi')
                api.command('EMU_SET video_dump_active 1')
            for _ in range(12):
                api.frames(120)
                if read('live_error'):raise AssertionError(('startup error',read('live_error')))
                if read('live_updates',2)>3:break
            else:raise AssertionError('startup did not finish')
            report['startup']={name:read(name,2 if name in ('live_frames','live_updates') else 1)
                               for name in ('live_enabled','live_busy','live_error','live_missed','live_frames','live_updates')}
            picture('mode-select')
            print('Startup:',report['startup'],flush=True)
            def check_room11():
                def safe_press(mask):
                    write('invulnerable_tick',255);press(mask)
                write('room10_door_open',1)
                seed_room(10);picture('room11-mixed-patrols')
                report['timing'].append(timing('room11-mixed-patrols',60))
                safe_press(32);assert read('current_room')==9
                safe_press(16);safe_press(16);assert read('current_room')==10
                for mask in (16,128,128,16):safe_press(mask)
                picture('room11-pushed-ball')
                safe_press(256);assert read('underground')
                safe_press(16);safe_press(64);picture('room11-tunnels')
                safe_press(256);safe_press(128)
                api.command('SET_INPUT 0 1 1000000');settle(100)
                assert read('player_action',2)==5 and read('held_ball')==0
                picture('room11-charged')
                api.command('SET_INPUT 0 65 1000000');settle(3)
                api.command('CLEAR_INPUT 0');settle(120)
                assert read('room11_door_open') and not api.memory('SRAM',symbols['room_balls']+6,1)[0]
                picture('room11-open-door')
                write('player_health',1)
                # Releasing a direction after the flip can leave one walking
                # step queued by the controller latch. Approach the alcove
                # from the verified right-hand corridor.
                assert read('player_cell_y')==5
                for _ in range(8-read('player_cell_x')):safe_press(128)
                assert read('player_cell_x')==8
                for mask in (16,16,64,64,64):safe_press(mask)
                api.command('SET_INPUT 0 1 1000000');settle(3)
                assert read('held_ball')==2
                api.command('SET_INPUT 0 129 1000000');settle(3)
                api.command('SET_INPUT 0 1 1000000');settle(40)
                api.command('CLEAR_INPUT 0');settle(3)
                safe_press(256);safe_press(64);safe_press(64);safe_press(256);safe_press(64)
                assert read('room11_heart_collected') and read('player_health')==4
                picture('room11-heart-collected')
                safe_press(8);picture('room11-pause');safe_press(1);picture('room11-resume')
            def check_quest_interactions():
                picture('first-room')
                press(64);press(16)
                assert read('player_cell_x')==4 and read('player_cell_y')==5
                before=api.memory('SRAM',symbols['room_holes'],132)
                press(1);assert read('screen',2)==6
                picture('welcome-sign')
                assert api.memory('SRAM',symbols['room_holes'],132)==before
                x,y=read('player_x'),read('player_y',2)
                settle(60)
                assert read('player_x')==x and read('player_y',2)==y
                press(1);assert read('screen',2)==3
                picture('welcome-sign-closed')
                press(64);press(16);press(16);press(16)
                assert read('player_cell_x')==3 and read('player_cell_y')==3
                press(1);assert read('screen',2)==6
                picture('kangaroon-sign')
                press(256);assert read('screen',2)==3
                picture('kangaroon-sign-closed')
                press(256);assert read('underground')
                api.command('SET_INPUT 0 32 1000000')
                observed=set()
                for i in range(24):
                    settle(1)
                    actor=api.memory('SRAM',symbols['mole_sprites'],16)
                    observed.add(tuple(v for i in range(4) for v in actor[i*4+2:i*4+4]))
                api.command('CLEAR_INPUT 0');settle(35)
                assert len(observed)>1
                picture('underground-animation')
                report['quest_interactions']=dict(signs=2,underground_animation_changed=True,sign_state_preserved=True)

            if vs_only or vs_unaligned:
                from vs_layout import layout
                fields=layout(OUT)
                def vswrite(name,value):
                    offset,size=fields[name]
                    api.command(f"WRITE_MEM SRAM {symbols['vs']+offset} "+' '.join(map(str,value.to_bytes(size,'little'))))
                write('screen',8,2);press(256,wait=5)
                report['timing']=[]
                for direction in range(4):
                    for state in (0,1,2,5):
                        for name,value in {'phase':3,'stage':0,'under':0,'held':255,'seconds':90,'hurt':255,
                            'muddy.x':63 if vs_unaligned else 64,'muddy.y':47 if vs_unaligned else 48,'muddy.dir':direction,
                            'jinbe.x':111 if vs_unaligned else 80,'jinbe.y':79 if vs_unaligned else 48,'jinbe.dir':direction,'jinbe.stun':0,
                            'jinbe.cooldown':40,'hoe_state':state,'hoe_tick':12,'hoe_x':96,'hoe_y':64,
                            'maggie_tick':0}.items():vswrite(name,value)
                        # Debugger setup teleports actors between unrelated
                        # cases. Treat that setup as a scene load; measure all
                        # subsequent game-driven pose/movement transitions.
                        write('scene_id',0);write('resident',0,2);write('live_enabled',0)
                        report['timing'].append(timing(f'vs-dir{direction}-hoe{state}',16))
                        picture(f'vs-dir{direction}-hoe{state}')
                if not vs_unaligned:
                    for name,value in {'round_ticks':899,'seconds':90,'muddy.x':64,'muddy.y':32,
                                       'jinbe.x':128,'jinbe.y':48,'hoe_state':0,'jinbe.cooldown':0,
                                       'maggie_tick':0,'hurt':255}.items():vswrite(name,value)
                    write('scene_id',0);write('resident',0,2);write('live_enabled',0)
                    report['timing'].append(timing('vs-maggie-full-visit',420))
                    picture('vs-maggie-hole')
                report['vs']=dict(directional_actions=16,maggie_visit=not vs_unaligned,unaligned=vs_unaligned,
                    scope='Actual VS game/view code through the shared bonus driver; isolated state setup. Paired network tested separately.')
            elif boss_only:
                for _ in range(3):press(256)
                seed_room(15);assert read('boss_hp')==4
                picture('boss-entry')
                report['timing']=[timing('boss-full-attack-cycle',340)]
                picture('boss-after-landing')
                # Isolate a normal B pull into the marked landing cell.
                seed_room(15);press(8)
                for n,v in [('player_cell_x',4),('player_cell_y',4),('player_x',64),('target_x',64),('facing_y',0),('facing',255),('invulnerable_tick',255)]:write(n,v)
                write('player_y',60,2);write('target_y',60,2)
                press(1,wait=5);press(64,wait=40)
                assert read('player_cell_x')==3
                write('boss_air',1);write('boss_tick',0);write('boss_x',48);write('boss_y',64)
                api.command('SET_INPUT 0 1 1000000');settle(5)
                assert read('held_ball')==0
                api.command('SET_INPUT 0 129 1000000');settle(4)
                api.command('SET_INPUT 0 1 1000000');settle(36)
                api.command('CLEAR_INPUT 0');settle(5)
                assert api.memory('SRAM',symbols['room_balls'],2)==bytes([3,4])
                picture('boss-pin-on-shadow')
                report['timing'].append(timing('boss-pin-landing',220))
                assert read('boss_hp')==3
                picture('boss-hit')
                # Isolate final-hit and post-victory exit behavior.
                press(8);write('boss_hp',1);write('boss_air',1);write('boss_tick',239)
                write('boss_x',48);write('boss_y',64)
                api.command(f"WRITE_MEM SRAM {symbols['room5_enemies']} 48 0 64 0")
                write('player_cell_x',6);write('player_cell_y',5);write('player_x',96);write('target_x',96)
                write('player_y',76,2);write('target_y',76,2);write('invulnerable_tick',255)
                press(1,wait=5);assert read('boss_won') and not read('boss_hp')
                picture('boss-defeated')
                press(8);write('player_cell_x',4);write('player_cell_y',7);write('player_x',64);write('target_x',64)
                write('player_y',108,2);write('target_y',108,2);press(1,wait=5)
                # Release while the next room loads. At the end of the load, one field more or
                # less decides whether held Down starts another step.
                api.command('SET_INPUT 0 32 1000000')
                for _ in range(80):
                    api.frames(1)
                    if read('current_room')==14:break
                api.command('CLEAR_INPUT 0');settle(5)
                assert read('current_room')==14 and read('player_cell_y')==5
                picture('boss-safe-return')
                report['boss']=dict(controller_pin_pull=True,landing_damage=True,defeat=True,safe_return=True,full_unassisted_win=False)
            elif tutorial_signs_only:
                for _ in range(3):press(256)
                entries=json.loads((ROOT/'data/tutorial_signs.json').read_text())['scenes']
                for index,entry in enumerate(entries):
                    press(8,wait=5);assert read('screen',2)==4
                    x,y=entry['cell'];y+=1
                    write('current_room',entry['room']);write('underground',0)
                    write('player_cell_x',x);write('player_cell_y',y)
                    write('player_x',x*16);write('target_x',x*16)
                    write('player_y',y*16-4,2);write('target_y',y*16-4,2)
                    write('facing_y',255);write('player_action',0,2)
                    write('held_ball',255);write('moving_ball',255);write('ball_motion',0,2)
                    write('invulnerable_tick',255)
                    # Isolate sign interactions; active enemies have their own tests.
                    for name,size in [('room_balls',48),('room5_enemies',45)]:
                        api.command(f"WRITE_MEM SRAM {symbols[name]} "+' '.join(['0']*size))
                    press(1,wait=5);assert read('screen',2)==3
                    press(1,wait=5);assert read('screen',2)==6,(entry['name'],read('player_action',2))
                    expected_scene=next(i+1 for i,v in enumerate(scenes) if v[0]==entry['name']+'_map')
                    assert read('scene_id')==expected_scene
                    frozen=[api.memory('SRAM',symbols[n],size) for n,size in [('room_holes',180),('room_balls',48),('room5_enemies',45),('invulnerable_tick',1)]]
                    settle(12);picture(entry['name'])
                    assert frozen==[api.memory('SRAM',symbols[n],size) for n,size in [('room_holes',180),('room_balls',48),('room5_enemies',45),('invulnerable_tick',1)]]
                    press([256,1,8][index%3],wait=5)
                    assert read('screen',2)==3 and read('current_room')==entry['room']
                    assert read('player_cell_x')==x and read('player_cell_y')==y
                    if index in (0,len(entries)-1):picture(entry['name']+'-closed')
                report['tutorial_signs']=dict(count=len(entries),modal_freeze=True,close_buttons=['A','B','Start'],isolated_enemies=True)
            elif room15_only:
                report['timing']=[]
                for _ in range(3):press(256)
                seed_room(14)
                report['timing'].append(timing('room15-entry',10))
                picture('room15-five-patrols')
                actors=api.memory('SRAM',symbols['mole_sprites'],128)
                assert all(actors[i*4]<160 for i in (8,12,16,20,24)) and actors[28*4]==142
                report['timing'].append(timing('room15-five-patrols',90))
                # BallState is eight uint8_t fields, with no ABI padding.
                press(8)
                ball=symbols['room_balls']
                api.command(f'WRITE_MEM SRAM {ball} 1 6 16 96 32 96 1 0')
                write('moving_ball',0);write('ball_motion',2,2);write('ball_motion_tick',0)
                write('throw_dx',1);write('throw_dy',0);write('invulnerable_tick',255)
                write('player_cell_x',4);write('player_cell_y',7)
                write('player_x',64);write('target_x',64);write('player_y',108,2);write('target_y',108,2)
                # Pause/resume restores the stamped background before the moving-ball test.
                press(1,wait=0);picture('room15-moving-ball')
                api.command('SET_INPUT 0 128 1000000')
                report['timing'].append(timing('room15-player-ball-and-patrols',90))
                api.command('CLEAR_INPUT 0')
                seed_room(14)

                def safe_press(mask):
                    write('invulnerable_tick',255);press(mask)
                for mask in (128,128,128,128,16,16,16,16):safe_press(mask)
                assert read('player_cell_x')==4 and read('player_cell_y')==2
                safe_press(16);safe_press(1);assert read('screen',2)==6
                picture('room15-sign');safe_press(1)
                safe_press(128);safe_press(256);settle(2)
                assert read('screen',2)==6 and read('room15_advice_seen') and read('underground')
                picture('room15-boss-advice');safe_press(1);settle(3)
                assert read('screen',2)==3
                picture('room15-underground');safe_press(256)
                # Isolate the restored floor for the lower stone. The host
                # fixture separately solves both stones with controller input.
                write('room15_door_open',2);safe_press(8);safe_press(1)
                picture('room15-lower-stone-open')
                write('room15_door_open',0);write('quest_surrender',3)
                safe_press(8);safe_press(16);safe_press(256);safe_press(256)
                assert read('screen',2)==3 and read('room15_door_open')==3 and read('room15_consumed_balls')==5
                picture('room15-both-stones-open')
                safe_press(32);safe_press(32);safe_press(32);safe_press(32)
                for _ in range(5):safe_press(64)
                assert read('current_room')==14 and read('player_cell_x')==0 and read('player_cell_y')==6
                safe_press(64);assert read('current_room')==12 and not read('room15_door_open')
                picture('room15-return');safe_press(128)
                assert read('current_room')==14 and not read('room15_consumed_balls')
                picture('room15-reentered')
                report['room15']=dict(five_patrols=True,sign_read=True,automatic_advice=True,isolated_lower_stone_floor=True,surrender_opens_both=True,return_and_temporary_reset=True)
            elif room14_only:
                assert api.command('AUDIO_DEBUG ENABLE')['built'], 'bonus verification needs the PWM-trace emulator'
                # Obtain offsets from AVR C, without assuming host struct alignment.
                fields=['phase','seconds','subsecond','score','cabbage']
                (OUT/'bonus-layout.c').write_text('#include <stddef.h>\n#include "vs_game.h"\nconst unsigned short layout[]={'+','.join('offsetof(MoleVs,'+f+')' for f in fields)+'};\n')
                subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-fdata-sections','-I'+str(ROOT),'-c',str(OUT/'bonus-layout.c'),'-o',str(OUT/'bonus-layout.o')],check=True)
                subprocess.run(['avr-objcopy','-O','binary','-j','.rodata.layout',str(OUT/'bonus-layout.o'),str(OUT/'bonus-layout.bin')],check=True)
                layout=dict(zip(fields,struct.unpack('<5H',(OUT/'bonus-layout.bin').read_bytes())))
                def bonus_write(field,value,size=1,offset=0):
                    addr=(symbols['vs']+layout[field]+offset)&4095
                    api.command(f'WRITE_MEM SRAM {addr} '+' '.join(map(str,int(value).to_bytes(size,'little'))))
                report['timing']=[]
                for _ in range(3):press(256)
                seed_room(13);picture('room14-entrance')
                press(16);press(16);press(1);assert read('screen',2)==6
                picture('room14-sign');press(1)
                press(256);press(16);press(16);press(256);press(16)
                assert read('player_cell_x')==4 and read('player_cell_y')==4 and not read('underground')
                picture('room14-marker');press(256);assert read('screen',2)==8
                picture('bonus-rules');press(1);assert read('screen',2)==3
                holes=api.memory('SRAM',symbols['room_holes'],168)
                press(256);press(256);assert read('screen',2)==9
                picture('bonus-underground');report['timing'].append(timing('bonus-underground',30))
                press(256);picture('bonus-surface');report['timing'].append(timing('bonus-surface',60))
                assert read('playSong')==1 and read('current_music')==4
                for attempt in range(4):
                    status=api.command('AUDIO_DEBUG STATUS');end=status['first_seq']+status['count']
                    seq=end-min(1024,status['count']);samples=[]
                    while seq<end:
                        events=api.command(f'AUDIO_DEBUG READ {seq} {min(256,end-seq)}')['events']
                        assert events
                        samples.extend(e['value'] for e in events);seq=events[-1]['seq']+1
                    if len(samples)>500 and max(samples)-min(samples)>8:break
                    settle(30)
                else:raise AssertionError('bonus audio remained silent')
                report['bonus_audio_pwm_range']=[min(samples),max(samples)]
                bonus_write('seconds',1,2);bonus_write('subsecond',59);settle(3)
                picture('bonus-timeout');assert not read('quest_bonus_won')
                press(256);assert read('screen',2)==3 and read('current_room')==13
                assert read('current_music')==3
                assert api.memory('SRAM',symbols['room_holes'],168)==holes
                picture('bonus-loss-return')
                press(256);press(256)
                for i in range(7):bonus_write('cabbage',6,offset=i*6+5)
                bonus_write('score',7)
                for offset,value in [(0,64),(1,0),(3,0),(5,2)]:bonus_write('cabbage',value,offset=7*6+offset)
                settle(3);assert read('quest_bonus_won');picture('bonus-cleared')
                press(256);assert read('screen',2)==3
                assert api.memory('SRAM',symbols['room_holes'],168)==holes
                press(8);picture('bonus-award-menu');press(1)
                report['room14']=dict(sign_read=True,rules_cancel=True,bonus_playable=True,timed_loss=True,isolated_final_cabbage_win=True,quest_state_preserved=True)
            elif room13_only:
                report['timing']=[]
                for _ in range(3):press(256)
                seed_room(12);picture('room13-patrols')
                report['timing'].append(timing('room13-patrols',60))
                def safe_press(mask):
                    write('invulnerable_tick',255);press(mask)
                for mask in (16,16,16,16,16,128,16,128,128,128,128,128,128):safe_press(mask)
                assert read('player_cell_x')==8 and read('player_cell_y')==2
                safe_press(256);safe_press(16)
                assert read('quest_surrender')==3 and read('underground')
                picture('surrender-collected')
                safe_press(16);safe_press(1);assert read('screen',2)==6
                picture('surrender-hint');safe_press(1)
                write('quest_cabbages',14)
                safe_press(8);picture('surrender-menu');safe_press(16);picture('surrender-selected')
                digits=arrays['room13_menu_digits']
                assert list(api.memory('SPIRAM',0xdd00+9*20+5,2))==[digits[12],digits[15]]
                safe_press(256);picture('surrender-confirm-yes')
                safe_press(128);picture('surrender-confirm-no');safe_press(256)
                assert read('screen',2)==4 and read('quest_surrender')==3 and not read('room13_door_open')
                safe_press(256);safe_press(1);assert read('quest_surrender')==3
                safe_press(256);safe_press(256)
                assert read('screen',2)==3 and read('quest_surrender')==1 and read('room13_door_open') and read('skipped_room')==13
                picture('surrender-used')
                seed_room(12);assert not read('room13_door_open') and read('quest_surrender')==1 and not read('skipped_room')
                picture('surrender-reset')
                report['room13']=dict(surrender_collected=True,hint_read=True,cancel_preserves_item=True,one_use_bypass=True,reset_does_not_clear_room=True,cabbage_menu_count=True)
            elif room12_only:
                report['timing']=[]
                for _ in range(3):press(256)
                seed_room(11);picture('room12-patrols')
                report['timing'].append(timing('room12-patrols',60))
                def safe_press(mask):
                    write('invulnerable_tick',255);press(mask)
                safe_press(64);safe_press(256);assert read('underground')
                for mask in (16,16,16,16,64,64,64,32,32,64):safe_press(mask)
                assert read('quest_recovery')==3 and read('player_cell_x')==4 and read('player_cell_y')==3
                picture('room12-recovery-collected')
                safe_press(16);safe_press(1);assert read('screen',2)==6
                picture('room12-hint');safe_press(1);assert read('screen',2)==3 and read('underground')
                write('player_health',1)
                write('quest_cabbages',14)
                safe_press(8);picture('recovery-menu');safe_press(16);picture('recovery-selected')
                digits=arrays['room12_menu_digits']
                assert list(api.memory('SPIRAM',0xdd00+9*20+5,2))==[digits[11+1],digits[11+4]]
                safe_press(256);assert read('screen',2)==7;picture('recovery-confirm-yes')
                safe_press(128);picture('recovery-confirm-no');safe_press(256)
                assert read('screen',2)==4 and read('quest_recovery')==3 and read('player_health')==1
                safe_press(256);safe_press(1);assert read('quest_recovery')==3
                safe_press(256);safe_press(256)
                assert read('screen',2)==3 and read('quest_recovery')==1 and read('player_health')==4 and read('underground')
                picture('recovery-used')
                safe_press(8);picture('recovery-empty-menu');safe_press(256)
                assert read('screen',2)==3 and read('quest_recovery')==1
                report['room12']=dict(recovery_collected=True,hint_read=True,cancel_preserves_item=True,one_use_full_heal=True,exit_resumes=True,cabbage_menu_count=True)
            elif quest_interactions_only:
                report['timing']=[]
                for _ in range(3):press(256)
                check_quest_interactions()
                report['timing'].append(timing('quest-idle',30))
            elif room11_only:
                report['timing']=[]
                for _ in range(3):press(256)
                check_room11()
            else:
                report['timing']=[]
                if room10_only:
                    for _ in range(3):press(256)
                else:
                    press(32);picture('mode-vs-cursor');press(32)
                    press(256);picture('file-select')
                    press(256);picture('intro')
                    press(256);picture('first-room')
                    report['timing'].append(timing('first-room',30))
                    press(256);picture('first-room-underground')
                    assert read('underground') and read('player_action',2)==0
                    api.command('SET_INPUT 0 1 1000');settle(6)
                    assert read('player_action',2)==4
                    picture('first-room-peek')
                    api.command('CLEAR_INPUT 0');settle()
                    seed_room(5);picture('room6-four-enemies')
                    report['timing'].append(timing('four-enemies',60))
                    seed_room(8);picture('room9-six-objects')
                    write('invulnerable_tick',255)
                    press(128,2,40);press(128,2,40);picture('room9-push')
                    api.command('SET_INPUT 0 1 1000000');settle(100)
                    assert read('player_action',2)==5 and read('action_tick')>=96
                    picture('room9-charged')
                    api.command('SET_INPUT 0 65 1000000');settle(3)
                    api.command('CLEAR_INPUT 0')
                    report['timing'].append(timing('throw-and-enemies',30));picture('room9-thrown')
                    press(8);picture('pause');press(1);picture('resume')
                seed_room(9);picture('room10-three-enemies')
                assert api.memory('SRAM',symbols['mole_sprites']+20*4,1)[0]>=160
                report['timing'].append(timing('room10-three-enemies',60))
                def safe_press(mask):
                    write('invulnerable_tick',255);press(mask)
                for _ in range(3):safe_press(128)
                safe_press(256);assert read('underground');picture('room10-tunnels')
                for _ in range(3):safe_press(128)
                safe_press(256);assert not read('underground')
                safe_press(16);safe_press(128);safe_press(128)
                write('invulnerable_tick',255)
                api.command('SET_INPUT 0 1 1000000');settle(100)
                assert read('player_action',2)==5 and read('action_tick')>=96
                picture('room10-charged')
                api.command('SET_INPUT 0 65 1000000');settle(3)
                api.command('CLEAR_INPUT 0');settle(30);picture('room10-flipped')
                for mask in (32,64,16,16):safe_press(mask)
                assert read('room10_door_open')
                assert api.memory('SRAM',symbols['room_balls']+6,1)==b'\x00'
                picture('room10-open-door')
                safe_press(8);picture('room10-pause');safe_press(1);picture('room10-resume')
                if not room10_only:check_room11()
            untouched=read('live_stack_free')
            report['stack_guard_untouched_bytes']=untouched
            report['stack_guard_required_bytes']=96
            report['pictures']=pictures
            report['pixels_verified']=sum(p['pixels'] for p in pictures)
            report['final']={name:read(name) for name in ('live_error','live_missed','live_peak')}
            assert untouched>=96,('stack reserve',untouched)
            assert not report['final']['live_error'] and not report['final']['live_missed']
            report['passed']=True
            api.command('QUIT')
        finally:
            name=(fault+'-verification.json') if fault else ('vs-verification.json' if vs_only else 'boss-verification.json' if boss_only else 'tutorial-signs-verification.json' if tutorial_signs_only else 'room15-verification.json' if room15_only else 'room14-verification.json' if room14_only else 'room13-verification.json' if room13_only else 'room12-verification.json' if room12_only else 'quest-interactions-verification.json' if quest_interactions_only else 'room11-verification.json' if room11_only else 'room10-verification.json' if room10_only else 'verification.json')
            (OUT/name).write_text(json.dumps(report,indent=2)+'\n')
            if api:api.close()
            if proc.poll() is None:proc.terminate()
            try:proc.wait(timeout=10)
            except subprocess.TimeoutExpired:
                proc.kill();proc.wait(timeout=10)
    print(json.dumps(report,indent=2))


if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--emulator')
    parser.add_argument('--fault',choices=('corrupt','no-spi'))
    parser.add_argument('--room10-only',action='store_true')
    parser.add_argument('--room11-only',action='store_true')
    parser.add_argument('--room12-only',action='store_true')
    parser.add_argument('--room13-only',action='store_true')
    parser.add_argument('--room14-only',action='store_true')
    parser.add_argument('--room15-only',action='store_true')
    parser.add_argument('--tutorial-signs-only',action='store_true')
    parser.add_argument('--boss-only',action='store_true')
    parser.add_argument('--vs-only',action='store_true')
    parser.add_argument('--quest-interactions-only',action='store_true')
    parser.add_argument('--out',help='scratch directory, optionally on a RAM-backed filesystem')
    parser.add_argument('--headless',action='store_true',help='Use CUEX headless API without SDL host devices')
    parser.add_argument('--vs-unaligned',action='store_true',help='Stress separated actors at sub-tile offsets through the shared VS driver')
    args=parser.parse_args();main(args.emulator,args.fault,args.room10_only,args.room11_only,args.out,args.quest_interactions_only,args.room12_only,args.room13_only,args.room14_only,args.room15_only,args.tutorial_signs_only,args.boss_only,args.vs_only or args.vs_unaligned,args.headless,args.vs_unaligned)
