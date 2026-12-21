"""Controller-only boot/play/pause smoke test of the integrated 256K cartridge.

Reuse the one existing CUzeBox executable. Debugger access is read-only;
assets, menus and the first room load through the real BL5 game path.
"""
import emulator_host
import hashlib,json,shutil,socket,subprocess,time,sys,bisect,collections
import check_emulator
from check_emulator import Api,ROOT
from PIL import Image


def main():
    source=ROOT/'build/full-color-256k/game'
    out=ROOT/'build/full-color-256k/game-check';out.mkdir(parents=True,exist_ok=True)
    normal=hashlib.sha256((ROOT/'default/GAUNT128.UZE').read_bytes()).hexdigest()
    for name in ('GAUNT256.UZE','Gauntlet.sym'):shutil.copy2(source/name,out/name)
    symbols={v[2]:int(v[0],16) for line in (out/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
    check_emulator.OUT=out
    with socket.socket() as probe:probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
    (out/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nDisplayGameOnly=1\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nSpiRamPagesMode=4\nAudioMasterVolume=0\n')
    report={'passed':False,'controller_only':True,
            'cartridge_sha256':hashlib.sha256((out/'GAUNT256.UZE').read_bytes()).hexdigest()};api=None
    log=(out/'emulator.log').open('w')
    proc=emulator_host.launch(out/'GAUNT256.UZE',out,log)
    try:
        end=time.monotonic()+25
        while api is None:
            try:api=Api(port,skip_frontend=False,resident_bootloader=True,rom_name='GAUNT256.UZE')
            except OSError:
                if time.monotonic()>end:raise
                time.sleep(.1)
        def read(name,n=1):return int.from_bytes(api.memory('SRAM',symbols[name],n),'little')
        def state():
            return {name:read(name,n) for name,n in (('gauntlet_frontend',1),('gauntlet_ready',1),('s240_error',1),('s240_enabled',1),('s240_busy',1),('render_lines_count',1),('player_px',2),('player_py',2),('player_health',2),('s240_missed',1),('s240_x',2),('s240_y',2))}
        def capture(label):
            path=out/(label+'.bmp')
            for _ in range(40):
                api.screenshot(path)
                if Image.open(path).convert('RGB').getbbox():break
                advance(1)
            assert Image.open(path).convert('RGB').getbbox(),('no visible frame',label,state())
            Image.open(path).save(path.with_suffix('.png'))
            report[label]=state()
            print(label,report[label],flush=True)
        def advance(n):
            api.frames(n)
            assert not read('s240_error'),('game error',state(),api.command('READ_REGS'))
        def tap(mask,pad=0,hold=6,settle=40,sample=None):
            if sample:
                fields=read('vsync_counter',2);missed=read('s240_missed');pictures=read('s240_frames',2)
                start_position=read('player_px',2),read('player_py',2)
                counters=api.memory('SRAM',symbols['hero_background']+23,8)
            api.command(f'SET_INPUT {pad} {mask} {hold+1}')
            if sample=='moving_sample' and '--profile-moving' in sys.argv:
                profile_updates(field_limit=24)
                remaining=hold-((read('vsync_counter',2)-fields)&65535)
                assert remaining>=0,'Moving profile exceeded held-input budget'
                advance(remaining)
            else:advance(hold)
            api.command(f'SET_INPUT {pad} 0 1');advance(settle)
            if sample:
                report[sample]=dict(fields=(read('vsync_counter',2)-fields)&65535,
                    missed_fields=(read('s240_missed')-missed)&255,
                    published_fields=(read('s240_frames',2)-pictures)&65535,
                    start_position=start_position,end_position=[read('player_px',2),read('player_py',2)])
                after=api.memory('SRAM',symbols['hero_background']+23,8)
                report[sample].update(patch_reclaims=(after[0]-counters[0])&255,
                    patched_pictures=(after[1]-counters[1])&255,retained_pictures=(after[7]-counters[7])&255)
        def ready(name):
            api.command('STEP_INTO')
            api.command(f'RUN_TO {symbols[name]//2}');api.wait()
            advance(2)
        for _ in range(20):
            advance(60)
            if read('gauntlet_frontend')==1 and read('s240_enabled')==1:break
        assert read('gauntlet_frontend')==1,state()
        ready('gauntlet_frontend_ready')
        advance(80)
        capture('title');tap(8);ready('gauntlet_frontend_ready');capture('count');assert read('gauntlet_frontend')==2
        tap(8);ready('gauntlet_frontend_ready');capture('select');assert read('gauntlet_frontend')==3
        tap(128);ready('gauntlet_frontend_ready');tap(8);ready('gauntlet_save_menu_ready');capture('save-menu')
        assert read('render_lines_count')==8,state()
        tap(1,settle=1)
        for _ in range(30):
            advance(60)
            if read('gauntlet_ready'):break
        assert read('gauntlet_ready'),state()
        advance(10);capture('level-1')
        assert read('gauntlet_spi_banks')==4
        # Check the integrated kernel, including missed-field admission.
        # Stopping at raster boundaries changes no game or renderer state.
        def at(name):
            api.command(f'RUN_TO {symbols[name]//2}');api.wait()
            return api.command('READ_REGS')['cycle']
        entry=at('fc_frame_entry')
        first=at('hsync_pulse');phase=int.from_bytes(api.memory('IO',0x84,2),'little')
        api.command('STEP_INTO');second=at('hsync_pulse')
        assert phase==47 and second-first==1820,('Integrated raster phase',phase,second-first)
        at('fc_frame_exit');next_entry=at('fc_frame_entry')
        assert (next_entry-entry)%476840==0,('Late field admission',next_entry-entry)
        report['raster_timing']=dict(first_hsync_timer=phase,line_cycles=second-first,
            admitted_picture_interval_cycles=next_entry-entry,field_cycles=476840)
        advance(2)
        def profile_updates(field_limit=None):
            profile_start=read('vsync_counter',2)
            samples=[];profile=None
            profile_tick=int(sys.argv[sys.argv.index('--profile-update')+1]) if '--profile-update' in sys.argv else 0
            find_patch='--profile-patch' in sys.argv;find_miss='--profile-miss' in sys.argv or ('--profile-moving' in sys.argv and '--trace-moving' not in sys.argv);patch_found=False;miss_found=False
            find_event=find_patch or find_miss
            for tick in range(64 if find_event else max(8,profile_tick+1)):
                begin=at('gauntlet_update_begin')
                before=api.memory('SRAM',symbols['hero_background']+24,1)[0] if find_patch else 0
                before_misses=read('s240_missed') if find_miss else 0
                profiling=find_event or tick==profile_tick
                if profiling:api.commands(['PROFILE CLEAR','PROFILE ON'])
                logic=at('gauntlet_monsters_begin');draw=at('gauntlet_monsters_end')
                if '--trace-moving' in sys.argv:
                    trace=dict(state=state(),context=list(api.memory('SRAM',symbols['hero_background'],32)),
                        prefix=list(api.memory('SPIRAM',248624,60)),
                        flags={name:read(name,n) for name,n in (('room_frames',2),('player_enabled',1),('player_exit',1),('player_transition',1),('player_pose',1),('dragon_scene',1),('link_state',1))},
                        shots=list(api.memory('SRAM',symbols['shots'],12)))
                    report.setdefault('moving_trace',[]).append(trace)
                end=at('gauntlet_frame_ready')
                if profiling:api.command('PROFILE OFF')
                patch_found=find_patch and api.memory('SRAM',symbols['hero_background']+24,1)[0]!=before
                miss_found=find_miss and read('s240_missed')!=before_misses
                if patch_found or miss_found or (not find_event and tick==profile_tick):
                    profile_tick=tick;profile=[]
                    report['profile_visible_actor_groups']=int.from_bytes(api.memory('SRAM',symbols['hero_background']+26,2),'little').bit_count()
                    for base in range(0,32768,512):
                        for block in api.commands([f'READ_PROFILE {pc} 64' for pc in range(base,base+512,64)]):profile.extend(block['samples'])
                    assert [v['pc'] for v in profile]==list(range(32768))
                    (out/'pc-profile.json').write_text(json.dumps(profile))
                samples.append(dict(restore=logic-begin,logic=draw-logic,composition=end-draw,total=end-begin))
                if patch_found or miss_found or (field_limit is not None and ((read('vsync_counter',2)-profile_start)&65535)>=field_limit):break
            report['update_stage_cycles']=samples
            report['profile_update']=profile_tick if profile is not None else None
            report['patch_profile_found']=patch_found if find_patch else None
            report['miss_profile_found']=miss_found if find_miss else None
            if profile is None:return
            named=sorted((address,name) for name,address in symbols.items() if address<65536)
            totals=collections.Counter()
            for sample in profile:
                if sample['cycles']:
                    ix=bisect.bisect_right(named,(sample['pc']*2,'\uffff'))-1
                    totals[named[ix][1]]+=sample['cycles']
            report['profile_top_labels']=totals.most_common(20)
            report['profile_includes_interrupts']=True
        before=read('player_px',2),read('player_py',2)
        tap(128,hold=40,settle=5,sample='moving_sample');capture('moved')
        assert (read('player_px',2),read('player_py',2))!=before,('player did not move',before)
        tap(256,hold=20,settle=5,sample='firing_sample');capture('fired')
        tap(8)
        for _ in range(20):
            advance(30)
            if read('hud_valid')&128 and read('s240_enabled')==1:break
        advance(120);capture('paused');assert read('monster_paused') and read('hud_valid')&128,state()
        tap(8,settle=180)
        for _ in range(20):
            advance(30)
            if not read('monster_paused') and not read('hud_valid')&128:break
        capture('resumed');assert not read('monster_paused'),state()
        before=read('player_px',2),read('player_py',2)
        tap(64,hold=30,settle=5,sample='resumed_moving_sample')
        assert (read('player_px',2),read('player_py',2))!=before,('player stuck after resume',before)
        initial_misses=read('s240_missed');fields=read('vsync_counter',2);published=read('s240_frames',2)
        reused=api.memory('SRAM',symbols['hero_background']+30,1)[0]
        patches=api.memory('SRAM',symbols['hero_background']+23,2)
        # Profile inside the same field budget: later idle frames may have
        # no changed actors left. Debugger pauses do not advance AVR cycles.
        find_event='--profile-patch' in sys.argv or '--profile-miss' in sys.argv
        if '--profile-stages' in sys.argv and find_event:profile_updates()
        remaining=240-((read('vsync_counter',2)-fields)&65535)
        assert remaining>=0,'Profiling exceeded the idle sample field budget'
        while remaining:
            count=min(60,remaining);advance(count);remaining-=count
        misses=(read('s240_missed')-initial_misses)&255
        report['idle_room_sample']=dict(fields=(read('vsync_counter',2)-fields)&65535,
            missed_fields=misses,published_fields=(read('s240_frames',2)-published)&65535,
            retained_pictures=(api.memory('SRAM',symbols['hero_background']+30,1)[0]-reused)&255,
            patched_pictures=(api.memory('SRAM',symbols['hero_background']+24,1)[0]-patches[1])&255,
            patch_reclaims=(api.memory('SRAM',symbols['hero_background']+23,1)[0]-patches[0])&255,
            misses_counted=True,deadline_pass=misses==0)
        capture('playing')
        if '--profile-stages' in sys.argv and not find_event:profile_updates()
        report['normal_sha256']=normal
        assert normal==hashlib.sha256((ROOT/'default/GAUNT128.UZE').read_bytes()).hexdigest()
        report['passed']=True
    finally:
        if api:
            if not report['passed']:
                report['failure_state']=state();report['failure_regs']=api.command('READ_REGS')
                report['failure_crc']=read('gauntlet_asset_crc',2)
                report['failure_banks']=read('gauntlet_spi_banks')
                api.screenshot(out/'failure.bmp')
                (out/'failure-sram.bin').write_bytes(api.memory('SRAM',0,4096))
                (out/'failure-spi.bin').write_bytes(api.memory('SPIRAM',0,131072))
            api.close()
        proc.terminate();proc.wait(timeout=10);log.close()
        (out/'result.json').write_text(json.dumps(report,indent=2))
    print(json.dumps(report,indent=2))


if __name__=='__main__':main()
