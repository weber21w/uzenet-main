"""Boot the shipped ROM/PAK and stress gameplay through CUzeBox's debug API.

Set CUZEBOX to an API-enabled CUzeBox executable. Health/ammunition are refreshed
in the debugger to sustain combat; inputs, rendering, doors and audio run normally.
"""
from pathlib import Path
import hashlib,json,os,shutil,socket,struct,subprocess,time,sys
from emulator_api import Api
R=Path(__file__).resolve().parents[1];O=R/'build/adpcm';D=O/'game-check';D.mkdir(exist_ok=True)
EMU=Path(os.environ.get('CUZEBOX','C:/uzebox-master/demos/SFA2/build/audio-fifo/cuzebox.exe' if os.name=='nt' else R.parent/'SFA2/build/audio-fifo/cuzebox.exe'))
L=json.loads((O/'emulator_layout.json').read_text())
symbols={p[-1].split('.lto_priv')[0]:int(p[0],16) for line in (O/'Wolfenduino.sym').read_text().splitlines() if len(p:=line.split()) in (3,4)}
with socket.socket() as probe:probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
pak=D/'WOLF3D.PAK'
if pak.exists():pak.unlink()
bundle=D/'WOLFEX.UZE'
if bundle.exists():bundle.unlink()
os.link(R/'default/WOLFEX.UZE',bundle)
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nAudioMasterVolume=0\nSpiRamPagesMode=8\n')
startup=None
if os.name=='nt':
    startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
api=None;report={'passed':False};log=(D/'emulator.log').open('w')
p=subprocess.Popen([str(EMU),str(D/'WOLFEX.UZE')],cwd=D,startupinfo=startup,stdout=log,stderr=log)
try:
    for attempt in range(100):
        try:api=Api(port);break
        except OSError:time.sleep(.1)
    assert api is not None
    def rd(name,n=1):return int.from_bytes(api.memory('SRAM',symbols[name],n),'little')
    def fb(name,n=1024):return api.memory('SRAM',rd(name,2),n)
    def write(address,values):api.command(f'WRITE_MEM SRAM {address&4095} '+' '.join(map(str,values)))
    def erd(offset,n=1):return int.from_bytes(api.memory('SRAM',symbols['engine']+offset,n),'little')
    def check_world_rows():
        cells=api.memory('SPIRAM',0x6000,3*4096)
        flags=api.memory('SPIRAM',0xb000,192)
        assert all(f in (0,1) for f in flags)
        for row in range(192):
            assert flags[row] or all(v==255 for v in cells[row*64:(row+1)*64]), ('Unmarked occupied row',row)
        report['world_row_checks']=report.get('world_row_checks',0)+1
    def check():
        assert rd('WolfAudio_error')==0
        assert rd('WolfSpi_faultCode')==0
        assert rd('audio_music_underruns')==0
        assert rd('audio_sfx_underruns',2)==0
        assert (api.command('READ_REGS')['pc']&0x7fff)<len((O/'Wolfenduino.bin').read_bytes())//2
    api.command('LOAD_ROM WAIT '+str(D/'WOLFEX.UZE'))
    api.command(f'RUN_TO {symbols["main"]//2}');api.wait()
    end=symbols['_end']&65535
    # At main entry only its return address is on the stack.
    sp=api.command('READ_REGS')['sp']
    write(end,[0xa5]*(sp-end+1))
    api.command(f'RUN_TO {symbols["WolfProfile_boot_load_begin"]//2}');api.wait()
    boot_begin=api.command('READ_REGS')['cycle']
    intro=fb('front_buffer')
    assert len(set(intro))>2
    api.frames(110);check()
    assert rd('render_lines_count')==128
    assert fb('front_buffer')==intro
    api.screenshot(D/'boot-intro.png')
    api.frames(15);check()
    assert rd('render_lines_count')==1 and rd('fg_color')==7
    api.screenshot(D/'boot-progress.png')
    api.command(f'RUN_TO {symbols["WolfProfile_boot_load_end"]//2}');api.wait();check()
    report['boot_load_cycles']=(api.command('READ_REGS')['cycle']-boot_begin)&0xffffffff
    assert rd('render_lines_count')==128 and rd('first_render_line')==52
    for batch in range(20):
        api.frames(30);check()
        if rd('spiram_adpcm_music_active') and rd('loadedSong')==19:break
    else:raise AssertionError('Menu did not finish loading')
    report['boot_frames']=api.command('GET_STATE')['frame']
    api.screenshot(D/'menu.png')
    for unused in range(2):
        api.command('SET_INPUT 0 8 8');api.frames(30);check()
    trigger=api.command('GET_STATE')['frame']
    api.command('SET_INPUT 0 8 8')
    api.command(f'RUN_TO {symbols["WolfProfile_load_begin"]//2}');api.wait();check()
    load_begin=api.command('READ_REGS')['cycle']
    report['splash_to_load_vsyncs']=api.command('GET_STATE')['frame']-trigger
    assert report['splash_to_load_vsyncs'] < 30, 'Loading still waits on the splash'
    splash=fb('front_buffer')
    assert len(set(splash))>2, 'Splash framebuffer is empty'
    api.frames(2);check()
    api.screenshot(D/'get-psyched.png')
    api.frames(108);check()
    assert rd('render_lines_count') == 128, 'Splash shortened before two seconds'
    assert fb('front_buffer')==splash
    api.frames(15);check()
    assert rd('render_lines_count') == 1, 'Loading did not switch to one scanline'
    assert rd('fg_color') == 7 and rd('bg_color') == 0
    assert rd('first_render_line') == 116
    bar = fb('front_buffer',128)
    assert sum(b.bit_count() for b in bar) < 128
    api.screenshot(D/'loading-progress.png')
    report['progress_pixels_at_125_fields'] = sum(b.bit_count() for b in bar)
    api.frames(180);check()
    bar2 = fb('front_buffer',128)
    # This bar measures the current resource, so it can restart when the
    # visibility transfer finishes and the music transfer begins.
    report['progress_pixels_at_305_fields'] = sum(b.bit_count() for b in bar2)
    assert 0 < report['progress_pixels_at_305_fields'] <= 128
    assert bar2 != bar, 'Loading progress did not change'
    api.screenshot(D/'loading-progress-later.png')
    api.command(f'RUN_TO {symbols["WolfProfile_load_end"]//2}');api.wait();check()
    report['level_load_cycles']=(api.command('READ_REGS')['cycle']-load_begin)&0xffffffff
    assert rd('render_lines_count') == 128 and rd('first_render_line') == 52
    assert rd('fg_color') == 255 and rd('bg_color') == 0
    if os.environ.get('WOLF_LOAD_ONLY'):
        report['passed']=True
        print(json.dumps(report,indent=2),flush=True)
        raise SystemExit(0)
    for batch in range(20):
        api.frames(300);check()
        if erd(L['state'])==4:break
    else:raise AssertionError('Gameplay did not start')
    assert rd('loadedSong')==0
    pak=(D/'WOLFEX.UZE').read_bytes()[65536:]
    _,_,count,directory,_=struct.unpack_from('<IHHII',pak)
    for i in range(count):
        rid,kind,flags,offset,size,unpacked=struct.unpack_from('<HBBIII',pak,directory+i*16)
        if rid==0x400:
            assert api.memory('SPIRAM',0x200000,size)==pak[offset:offset+size]
            report['pvs_loaded_bytes']=size
            break
    else:raise AssertionError('Missing level-zero visibility table')
    for song,bank in ((20,45),(22,40)):
        resident=(R/f'build/audio/music{song:02d}.ad4').read_bytes()
        assert api.memory('SPIRAM',bank*65536,len(resident))==resident, 'Resident music overwritten during level load'
    report['resident_music_bytes']=306918+305660
    effects=(R/'build/audio/sfx.ad2').read_bytes()
    assert api.memory('SPIRAM',0x20000,len(effects))==effects
    music=(R/'build/audio/music00.ad4').read_bytes()
    assert api.memory('SPIRAM',0x40000,len(music))==music
    api.screenshot(D/'game-start.png')
    if os.environ.get('WOLF_WORLD_ROWS_CHECK'):check_world_rows()
    if os.environ.get('WOLF_WORLD_BENCH'):
        from bench_world import capture
        capture(api, symbols, L, O, check)
        if not os.environ.get('WOLF_RENDER_BENCH'):
            report['passed']=True
            raise SystemExit(0)
    if os.environ.get('WOLF_RENDER_BENCH'):
        from bench_renderer import capture
        capture(api, symbols, L, O, check)
        report['passed']=True
        raise SystemExit(0)
    api.command(f'RUN_TO {symbols["WolfProfile_frame_begin"]//2}');api.wait();check()
    stress_start_vsync=api.command('GET_STATE')['frame']
    start_frame=erd(L['frame'],2);door_positions=set();effects=set();seen_enemy=False
    duration=int(os.environ.get('WOLF_STRESS_SECONDS','120'))
    previous_music_pos=rd('musicPos',4);music_wraps=0
    segment_ends={previous_music_pos+rd('musicLeft',4)}
    # Include walking into the starting door, rotating, strafing and held fire.
    patterns=[17,17,17,129,17,65,257,1025,2049,1,17,129]
    for step in range(duration):
        for offset in (L['player'],L['remote_player']):
            write(symbols['engine']+offset+L['hp'],[100])
            write(symbols['engine']+offset+L['weapon']+1,[99])
        api.command(f'SET_INPUT 0 {patterns[step%len(patterns)]} 60')
        api.command(f'SET_INPUT 1 {1 if step%3 else 17} 60')
        api.frames(60);check()
        # A field boundary can stop between the multi-instruction updates of
        # musicPos and musicLeft (even between bytes of a 32-bit store). Read
        # their invariant at a game-frame boundary, outside the refill code.
        api.command(f'RUN_TO {symbols["WolfProfile_frame_begin"]//2}');api.wait();check()
        assert erd(L['state'])==4,('Left gameplay',step,erd(L['state']))
        music_pos=rd('musicPos',4)
        music_wraps += music_pos < previous_music_pos
        previous_music_pos=music_pos
        segment_ends.add(music_pos+rd('musicLeft',4))
        effects.add(rd('sfxPos',4));seen_enemy |= bool(rd('spiram_adpcm_sfx_active',2)&0xff00)
        doors=api.memory('SPIRAM',0x5800,64*L['door_size'])
        for i in range(64):
            if doors[i*8+6]:door_positions.add(i)
        assert api.memory('SRAM',end,32)==bytes([0xa5])*32,'Stack reached static SRAM'
        if step%20==0:
            if os.environ.get('WOLF_WORLD_ROWS_CHECK'):check_world_rows()
            print(f'Gameplay stress {step+1}/{duration}: no faults or underruns',flush=True)
    api.screenshot(D/'game-stress.png')
    low=api.memory('SRAM',end,sp-end+1)
    untouched=next((i for i,b in enumerate(low) if b!=0xa5),len(low))
    assert door_positions,'No door motion exercised'
    assert len(effects)>1,'No effect retriggers exercised'
    if os.environ.get('WOLF_AUDIO_LOOP_CHECK'):
        meta=json.loads((R/'build/audio/audio.json').read_text())['music'][0]
        assert segment_ends=={0x40000+meta['loop_byte'],0x40000+meta['bytes']},segment_ends
        assert music_wraps>0,'Did not exercise the music loop wrap'
    report.update(gameplay_vsyncs=api.command('GET_STATE')['frame']-stress_start_vsync,music_wraps=music_wraps,music_segment_endpoints=sorted(segment_ends),game_frames_advanced=(erd(L['frame'],2)-start_frame)&65535,
        doors_moved=len(door_positions),effect_positions=len(effects),enemy_lane_observed=seen_enemy,
        stack_min_unused_bytes=untouched,music_underruns=rd('audio_music_underruns'),sfx_underruns=rd('audio_sfx_underruns',2),
        pak_sha256=hashlib.sha256((D/'WOLFEX.UZE').read_bytes()[65536:]).hexdigest(),
        rom_sha256=hashlib.sha256((O/'Wolfenduino.bin').read_bytes()).hexdigest())
    if os.environ.get('WOLF_PROFILE'):
        from profile_game import capture
        capture(api, symbols, O, rd, check)
    if os.environ.get('WOLF_SFX_SWEEP'):
        api.close()
        subprocess.run([sys.executable,str(R/'Tools/check_sfx_emulator.py'),str(port)],check=True)
        api=Api(port);api.command('PAUSE');check()
    if os.environ.get('WOLF_COMBAT_CHECK'):
        api.command('CLEAR_INPUT 0');api.command('CLEAR_INPUT 1');api.frames(20)
        for gun,label,low,high in ((2,'machinegun',27,31),(3,'chaingun',55,60)):
            write(symbols['engine']+L['player']+L['weapon'],[gun,99,0,0,0])
            api.command('SET_INPUT 0 1 300')
            for second in range(5):
                write(symbols['engine']+L['player']+L['hp'],[100])
                api.frames(60);check()
            shots=99-erd(L['player']+L['weapon']+1)
            assert low<=shots<=high, (label+' real-time cadence',shots)
            report[label+'_shots_in_five_seconds']=shots
            api.command('CLEAR_INPUT 0');api.frames(20)
    if os.environ.get('WOLF_VIDEO_CHECK'):
        api.command('SET_INPUT 0 0 1');api.command('SET_INPUT 1 0 1');api.frames(20);check()
        assert rd('vm23_scanline')==1
        buffers={symbols['vm23_buffer_a']&65535,symbols['vm23_buffer_b']&65535}
        previous=None
        for flip in range(12):
            api.command(f'RUN_TO {symbols["ArduboyDisplay"]//2}');api.wait();check()
            phase=rd('sync_phase');pulse=rd('sync_pulse')
            first=253-rd('first_render_line');last=first-rd('render_lines_count')
            assert phase!=1 or pulse>=first or pulse<last, 'Swap during active scanout'
            old_draw=rd('sBuffer',2);old_front=rd('front_buffer',2)
            assert {old_draw,old_front}==buffers
            if previous is not None:assert fb('front_buffer')==previous, 'Renderer modified active scanout'
            pixels=fb('sBuffer')
            api.command(f'RUN_TO {symbols["WolfProfile_frame_begin"]//2}');api.wait();check()
            assert rd('front_buffer',2)==old_draw and rd('sBuffer',2)==old_front
            assert fb('front_buffer')==pixels
            previous=pixels
        for button,name in ((4,'automap'),(8,'pause')):
            api.command(f'SET_INPUT 0 {button} 8');api.frames(40);check()
            assert rd('vm23_scanline')==0, name+' should be solid'
            api.screenshot(D/(name+'-solid.png'))
            resume=8 if name=='pause' else button
            api.command(f'SET_INPUT 0 {resume} 8');api.frames(40);check()
            assert rd('vm23_scanline')==1, name+' did not return to fast gameplay'
        report['video_checks']={'safe_pointer_swaps':12,'solid_automap':True,'solid_pause':True}
        api.command(f'RUN_TO {symbols["WolfProfile_scene_begin"]//2}');api.wait()
        write(symbols['engine']+L['state'],[5])
        write(symbols['engine']+L['frame'],[0,0])
        for frame in range(4):
            if frame:
                api.command(f'RUN_TO {symbols["WolfProfile_scene_begin"]//2}');api.wait()
                assert rd('vm23_scanline')==0, 'Death effect should be solid'
            before=fb('front_buffer')
            api.command(f'RUN_TO {symbols["WolfProfile_scene_end"]//2}');api.wait();check()
            after=fb('sBuffer')
            assert all((a|b)==b for a,b in zip(after,before)), 'Death static lost prior pixels'
            assert after!=before, 'Death static did not accumulate'
        report['video_checks']['cumulative_death_frames']=4
        for death_frame in (0,8,16,24,32,40,48,56,75):
            api.command(f'RUN_TO {symbols["WolfProfile_scene_begin"]//2}');api.wait()
            write(symbols['engine']+L['frame'],[death_frame,0])
            api.command(f'RUN_TO {symbols["WolfProfile_frame_begin"]//2}');api.wait();check()
            remaining=7-min(death_frame//8,7)
            assert rd('fg_color')==7|(remaining<<3)|((remaining>>1)<<6)
            assert rd('bg_color')==0
        api.frames(3);api.screenshot(D/'death-red.png');check()
        api.command(f'RUN_TO {symbols["WolfProfile_scene_begin"]//2}');api.wait()
        write(symbols['engine']+L['state'],[4])
        api.command(f'RUN_TO {symbols["WolfProfile_frame_begin"]//2}');api.wait();check()
        assert rd('fg_color')==255 and rd('bg_color')==0
        report['video_checks']['death_palette_steps']=8
        report['video_checks']['palette_restored']=True
    if os.environ.get('WOLF_RANGE_CHECK'):
        depths=[]
        # Synthetic geometry replaces the level: its source region must use
        # an all-visible mask instead of the original level's static PVS.
        for offset in range(0,512,128):
            api.command(f'WRITE_MEM SPIRAM {0x200000+264*512+offset} '+' '.join(['255']*128))
        for walls,expected in (((30,),8),((40,),0),((20,30),31)):
            api.command(f'RUN_TO {symbols["WolfProfile_scene_begin"]//2}');api.wait()
            write(symbols['engine']+L['state'],[4])
            write(symbols['engine']+L['player'],[16,2,16,2,0]) # (16.5,16.5), east
            write(symbols['engine']+L['map'],[13,8])
            write(symbols['engine']+L['world'],[0]*(L['menu']-L['world']))
            level=bytearray(0x4000)
            window=bytearray(256)
            for x in walls:
                for z in range(64):
                    level[(z*64+x)*2]=1
                    level[0x2000+(x*64+z)*2]=1
                    if 13<=x<29 and 8<=z<24:window[(z&15)*16+(x&15)]=1
            for offset in range(0,len(level),128):
                api.command(f'WRITE_MEM SPIRAM {offset} '+' '.join(map(str,level[offset:offset+128])))
            for offset in range(0,256,128):
                api.command(f'WRITE_MEM SPIRAM {0x9800+offset} '+' '.join(map(str,window[offset:offset+128])))
            api.command(f'RUN_TO {symbols["WolfProfile_scene_end"]//2}');api.wait();check()
            # Renderer is Engine's first member; its 4 flag bytes and 16-byte
            # view precede the depth array (see Renderer.h, AVR byte alignment).
            depth=api.memory('SRAM',symbols['engine']+20+64,1)[0]
            assert depth==expected, ('Far-wall fixture',walls,depth,expected)
            depths.append(depth)
        report['range_center_depths']=depths
    if os.environ.get('WOLF_CROSSHAIR_CHECK'):
        api.command('CLEAR_INPUT 0');api.command('CLEAR_INPUT 1')
        report['crosshair_phases']=[]
        for phase in (0,8):
            api.command(f'RUN_TO {symbols["WolfProfile_scene_begin"]//2}');api.wait()
            write(symbols['engine']+L['frame'],[phase,0])
            api.command(f'RUN_TO {symbols["WolfProfile_raster_end"]//2}');api.wait();check()
            pixels=fb('sBuffer')
            report['crosshair_phases'].append([[int(bool(pixels[x+(y//8)*128]&(1<<(y%8)))) for x in range(63,66)] for y in range(30,35)])
            api.command(f'RUN_TO {symbols["WolfProfile_frame_begin"]//2}');api.wait()
            api.frames(3);api.screenshot(D/f'crosshair-{phase}.png')
        assert report['crosshair_phases'][0]!=report['crosshair_phases'][1]
    if os.environ.get('WOLF_ENDLEVEL_CHECK'):
        api.command('CLEAR_INPUT 0');api.command('CLEAR_INPUT 1')
        report['endlevel_checks']=[]
        for level,menu,boss,song,bank in ((8,'Menu_FloorComplete',True,22,40),(0,'Menu_FloorComplete',False,22,40),(58,'Menu_YouWin',True,20,45)):
            api.command(f'RUN_TO {symbols["WolfProfile_frame_begin"]//2}');api.wait()
            write(symbols['engine']+L['map']+L['level'],[level])
            write(symbols['engine']+L['player']+L['hp'],[100])
            # Engine's packed uint8 fields: exitTile and bossVictoryTimer follow state by 7/8.
            write(symbols['engine']+L['state']+7,[0,1 if boss else 0])
            write(symbols['engine']+L['state'],[4 if boss else 8])
            started=api.command('GET_STATE')['frame']
            for step in range(3):
                # Pass a distinct marker so RUN_TO cannot re-stop at the current PC.
                api.command(f'RUN_TO {symbols["WolfProfile_scene_end"]//2}');api.wait();check()
                api.command(f'RUN_TO {symbols["WolfProfile_frame_begin"]//2}');api.wait();check()
                assert rd('render_lines_count')==(129 if rd('vm23_scanline') else 128), 'Cached music entered loading display'
                if erd(L['state'])==1:break
            fields=api.command('GET_STATE')['frame']-started
            assert fields<=10, ('Cached transition blocked', fields)
            assert erd(L['state'])==1 and erd(L['menu'],2)==symbols[menu], (level,erd(L['state']),erd(L['menu'],2),symbols[menu],fields,erd(L['state']+8))
            assert rd('loadedSong')==song and rd('musicBank')==bank
            assert rd('fg_color')==255 and rd('spiram_adpcm_music_active')
            api.frames(3);check();api.screenshot(D/f'endlevel-{level}-menu.png')
            wraps=0
            if boss:
                meta=json.loads((R/'build/audio/audio.json').read_text())['music'][song]
                previous=rd('musicPos',4);ends=set()
                for sample in range(12):
                    api.frames(240)
                    api.command(f'RUN_TO {symbols["WolfProfile_frame_begin"]//2}');api.wait();check()
                    pos=rd('musicPos',4);left=rd('musicLeft',4)
                    assert bank*65536 <= pos <= bank*65536+meta['bytes']
                    ends.add(pos+left)
                    if pos<previous:wraps+=1
                    previous=pos
                assert wraps>0, 'Resident music did not loop'
                assert ends=={bank*65536+meta['loop_byte'],bank*65536+meta['bytes']}, ends
            report['endlevel_checks'].append({'level':level,'menu':menu,'boss_timer':boss,'transition_fields':fields,'music_wraps':wraps})
    report['passed']=True
    print(json.dumps(report,indent=2),flush=True)
finally:
    (O/('render-bench-checks.json' if os.environ.get('WOLF_RENDER_BENCH') else 'loading-checks.json' if os.environ.get('WOLF_LOAD_ONLY') else 'game-emulator-checks.json')).write_text(json.dumps(report,indent=2)+'\n')
    if api:
        try:api.command('QUIT')
        except Exception:pass
        api.close()
    try:p.wait(timeout=5)
    except subprocess.TimeoutExpired:p.terminate();p.wait(timeout=5)
    log.close()


