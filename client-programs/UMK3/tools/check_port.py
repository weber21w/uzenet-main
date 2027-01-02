"""Exercise the actual AVR ROM in CUzeBox, with only the UZE on its SD root."""
import argparse,json,shutil,socket,subprocess,time
from pathlib import Path
from native_picture import Pictures,asset_dir
import numpy as np
from PIL import Image
from emulator_api import Api
ROOT=Path(__file__).resolve().parents[1]
OUT=asset_dir()
RUN=ROOT/'build/smoke'

def main():
    global RUN
    parser=argparse.ArgumentParser();parser.add_argument('--stack-probe',action='store_true');parser.add_argument('--diagnostic-program',type=Path);parser.add_argument('--feature',help='run only tools/check_NAME.py');parser.add_argument('--rom',type=Path);parser.add_argument('--symbols',type=Path);parser.add_argument('--report',type=Path);parser.add_argument('--action-case',choices=['core','pixels','recoil','fractions','world']);parser.add_argument('--round-case',choices=['contacts','finish']);parser.add_argument('--clock-only',action='store_true');parser.add_argument('--input-timing-case',choices=['cancels']);parser.add_argument('--input-timing-only',action='store_true');parser.add_argument('--native-world-only',action='store_true');parser.add_argument('--corner-juggle-only',action='store_true');parser.add_argument('--frontend-only',action='store_true');parser.add_argument('--music-only',action='store_true');parser.add_argument('--rounds-only',action='store_true');parser.add_argument('--palette-only',action='store_true');parser.add_argument('--world-only',action='store_true');parser.add_argument('--casts-only',action='store_true');parser.add_argument('--cast-case',choices=['smoke','edges','visuals','prezaps','flight','low']);parser.add_argument('--air-combos-only',action='store_true');parser.add_argument('--air-combo-case',choices=['smoke','edges','visuals','cpu','interrupts','chains']);parser.add_argument('--landing-only',action='store_true');parser.add_argument('--landing-case',choices=['smoke','edges']);parser.add_argument('--punches-only',action='store_true');parser.add_argument('--punch-case',choices=['smoke','visuals','trade']);parser.add_argument('--combos-only',action='store_true');parser.add_argument('--combo-case',choices=['smoke','timing','graphs','visuals']);parser.add_argument('--throws-only',action='store_true');parser.add_argument('--throw-case',choices=['smoke','edges','phases','release']);parser.add_argument('--movement-only',action='store_true');parser.add_argument('--movement-case',choices=['interactions']);parser.add_argument('--specials-only',action='store_true');parser.add_argument('--input-run-only',action='store_true');parser.add_argument('--combat-only',action='store_true');parser.add_argument('--native-only',action='store_true');parser.add_argument('--extended-only',action='store_true');parser.add_argument('--actions-only',action='store_true');parser.add_argument('--getup-case',choices=['reactions','throws','commands']);parser.add_argument('--native-fighter',type=int,choices=[1,2,3,4,5,6,7,8]);parser.add_argument('--native-case',choices=['paired-fractions','paired-pictures','object-flag-throws','paired-projectile','object-flags','air-slam-edges','air-slam','air-slam-smoke','clone-edges','clone','clone-view','clip','rules','idle','ground','controls','damage','reaction','dispatch','protection','run','getup','motion','render','velocity','ken','block-exit','swipe','swipe-pixels','swipe-interrupts','normal-return','terminal-dispatch','return-guard','uppercut-wait','cap-ground','cap-eligibility','height','height-ground','combo-airborne','combo-flight','sky-ice-worlds','sky-ice-pixels','sky-ice-edges','sky-ice','projectile-clipping','presentation','cast-reentry','air-cast-pixels','air-cast-edges','air-cast','liu-bike-edges','liu-bike','priority','kano-rules','button-clock','collapse','nocol-casts','leg-ko','leg-edges','leg','bike-edges','bike','third-age']);parser.add_argument('--combat-case',choices=['edges']);parser.add_argument('--special-case',choices=['opposing','liu']);parser.add_argument('--run-dir',type=Path);options=parser.parse_args()
    if not options.report and options.native_only and options.native_case in ('paired-fractions','paired-pictures','object-flag-throws','paired-projectile','object-flags','air-slam-edges','air-slam','air-slam-smoke','clone-edges','clone','clone-view','swipe','swipe-pixels','swipe-interrupts','normal-return','terminal-dispatch','return-guard','uppercut-wait','cap-ground','cap-eligibility','height','height-ground','combo-airborne','combo-flight','sky-ice-worlds','sky-ice-pixels','sky-ice-edges','sky-ice','projectile-clipping','presentation','cast-reentry','air-cast-pixels','air-cast-edges','air-cast','liu-bike-edges','liu-bike','priority','kano-rules','button-clock','collapse','nocol-casts','leg-ko','leg-edges','leg','bike-edges','bike','third-age'):options.report=OUT/(options.native_case+'-checks.json')
    if options.run_dir:RUN=options.run_dir.resolve()
    RUN.mkdir(parents=True,exist_ok=True)
    for p in RUN.glob('*.DAT'):p.unlink()
    from check_rom_pool import install_rom
    install_rom(options.rom or ROOT/'default/UMK3.UZE',RUN/'UMK3.UZE',ROOT/'build/rom-pool')
    if not options.rom and not options.symbols:
        binary=(OUT/'MK.bin').read_bytes()
        assert (RUN/'UMK3.UZE').read_bytes()[512:512+len(binary)]==binary,'ROM and linked symbols differ; rebuild the candidate before running checks'
    if options.diagnostic_program:
        assert options.feature in ('wasted_release','audio_service','pause_pixels','ground_controls','render_profile','hsync_audio','round_endings','music_loops','extended','casts','paired_projectile','cyrax','legs','bike','bike_edges','liu_bike','air_slam','palette','idle','cpu_zap','cpu_move_turn','cpu_wait','cpu_hangout','cpu_turn','cpu_charge','cpu_backup','cpu_entry','cpu_rapid_boxes','human_punch_regression','cpu_rapid','cpu_native_binding','corner_juggle','reaction_phases','protection','native_height','render_roster','projectile_clipping','clone_view','bomb_view','world','freeze_cadence'),'Split diagnostic is restricted to explicit native regression fixtures'
        shutil.copy2(options.diagnostic_program,RUN/'native-ai.hex')
    config=RUN/'config.cfg'
    config.write_text('SpiRamPagesMode=8\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nAudioMasterVolume=0\n')
    symbols={p[-1].split('.lto_priv.')[0]:int(p[0],16) for l in (options.symbols or OUT/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
    for name,offset in [('mk_clone_stamp',130),('mk_command_velocity',28),('mk_object_velocity',158),('mk_dispatch_pose',140),('mk_dispatch_face',144),('mk_react_pending',146),('mk_dispatch_first',148),('mk_throw_victim_tick',150),('mk_throw_saved_face',151),('mk_throw_velocity',152),('mk_unthrowable',156),('mk_run_velocity',158),('mk_special_choice',166)]:
        symbols[name]=symbols['walk_cache']+offset
    for offset,name in enumerate(['mk_shake','mk_shake_left','shake_shown','mk_combo_message','','mk_combo_message_age','combo_side','draw_combo','','mk_combo_damage','','cpu_tick','cpu_plan','cpu_guard','cpu_seen','cpu_special_cooldown','mk_invisible','','shot_skip']):
        if name and name not in symbols:symbols[name]=symbols['mk_load_bitmap']+offset
    with socket.socket() as sock:
        sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    log=(RUN/'emulator.log').open('w')
    proc=subprocess.Popen([str(ROOT.parents[1]/'tools/CUzeboxEX/cuzebox'),'--headless','--paused','--unthrottled','--api-port',str(port),'--config',str(config),str(RUN/('native-ai.hex' if options.diagnostic_program else 'UMK3.UZE'))],cwd=RUN,stdout=log,stderr=log)
    api=None;stack_guard=None;stack_error=None
    report={'passed':False,'uze_sha256':__import__('hashlib').sha256((RUN/'UMK3.UZE').read_bytes()).hexdigest(),'cases':[]}
    if options.diagnostic_program:
        report['diagnostic_data_carrier_sha256']=report.pop('uze_sha256')
        report['diagnostic_hex_sha256']=__import__('hashlib').sha256(options.diagnostic_program.read_bytes()).hexdigest()
        report['production_ready']=False
        report['split_diagnostic_only']=True
    try:
        for _ in range(100):
            try:api=Api(port);break
            except OSError:
                if proc.poll() is not None:raise RuntimeError('Emulator exited')
                time.sleep(.1)
        assert api,'Emulator did not start'
        # The API can accept commands before the command-line ROM finishes
        # loading. Its SRAM writes are ignored until then. Reach main after
        # CRT initialization, then verify the reserve was actually planted.
        api.command(f'RUN_TO {symbols["main"]//2}');api.wait()
        if options.feature=='frame_tail_storage':
            from check_frame_tail_storage import seed
            seed(api);report['frame_tails_seeded_before_initialization']=True
        if options.diagnostic_program or options.stack_probe:api.command('STACK_PROBE ON')
        stack_guard=symbols['__bss_end']&65535
        api.command(f'WRITE_MEM SRAM {stack_guard&4095} '+' '.join(['165']*16))
        assert api.memory('SRAM',stack_guard,16)==bytes([165])*16,'stack reserve was not initialized'
        report['stack_guard_planted']=True
        low=stack_guard&4095
        api.command(f'WATCH SET 0 SRAM W {low} {min(4095,low+15)}')
        if low+15>4095:api.command(f'WATCH SET 1 SRAM W 0 {low+15-4096}')
        api.symbol_file=options.symbols or OUT/'MK.sym'
        api.report_file=options.report or OUT/'render-checks.json'
        from native_fixture import Scene
        scene=Scene(api,symbols)
        def read(name,n=1):return scene.read(name,n)
        def num(name,n=1):return int.from_bytes(read(name,n),'little')
        def write(name,data):scene.write(name,data)
        def run(name):
            api.command('STEP_INTO');api.command(f'RUN_TO {symbols[name]//2}');api.wait()
        def press(key,player=0,frames=6):
            api.command(f'SET_INPUT {player} {key} 120');api.frames(frames)
            api.command(f'CLEAR_INPUT {player}');api.frames(3)
        if 'mk_title_ready' in symbols:
            run('mk_title_ready');api.frames(4)
            assert num('mk_front_state')==1 and num('mk_music')==10
            front=(OUT/'FRONT.DAT').read_bytes()
            if 'runtime_rules' in symbols:
                rules=json.loads((OUT/'runtime-rules.json').read_text());a=rules['front_offset'];n=rules['bytes']
                assert read('runtime_rules',n)==front[a:a+n],'embedded immutable rules cache differs from front bank'
                report['runtime_rules_cache_bytes']=n
            assert read('walk_palette',16)==front[10496:10512]
            assert api.memory('SPIRAM',61*65536,10240)==front[10512:20752]
            report['boot_title_underflows']=[num('mk_audio_underflows'),num('audio_music_underruns'),*read('audio_sfx_underruns',2)]
            assert report['boot_title_underflows']==[0,0,0,0],'title startup starved audio'
            api.screenshot(OUT/'title-emulator.png')
            # Either pad starts the game; a held Start must not also select.
            api.command('SET_INPUT 1 8 120');run('mk_front_ready');api.frames(6)
            assert num('mk_front_state')==2,'title Start leaked into selection'
            api.command('CLEAR_INPUT 1');api.frames(3)
            assert num('mk_music')==9
            report['cases'].append('Native PS1 title pixels/palette, pad 2 Start, selection without held-Start confirmation')
        else:run('mk_front_ready')
        if options.frontend_only:
            from check_select import exercise as check_select
            report['selection']=check_select(api,symbols)
            report['missed_video_deadlines']=num('walk_missed');report['audio_underflows']=num('mk_audio_underflows')
            assert report['missed_video_deadlines']==report['audio_underflows']==0
            report['passed']=True
            return
        assert num('walk_error')==0
        api.frames(4);api.screenshot(OUT/'menu-emulator.png')
        assert read('mk_fighter',2)==bytes([1,2])
        press(128);assert num('mk_fighter')==2
        press(64);assert num('mk_fighter')==1
        press(32);assert num('mk_fighter')==6
        press(16);assert num('mk_fighter')==1
        press(4);assert num('mk_game_mode')==0
        press(4);assert num('mk_game_mode')==1
        press(8);assert num('mk_front_state')==3
        press(128,1);assert read('mk_fighter',2)==bytes([1,3])
        press(8,1)
        if options.native_only and options.native_case=='render':
            run('mk_presented')
            # The initial fight image is complete; scanout starts next. Probe the
            # bank loaded by the raster, including that image's first hold.
            scanouts=[]
            for _ in range(16):
                run('walk_video');run('walk_line');regs=api.command('READ_REGS')['regs']
                assert regs[8]==128,'startup probe missed the first fight raster row'
                scanouts.append(dict(field=num('vsync_counter',2),bank=regs[3]))
            changes=[scanouts[0]['field']]+[b['field'] for a,b in zip(scanouts,scanouts[1:]) if a['bank']!=b['bank']]
            assert len(changes)>2,'startup probe did not observe recurring fight presentations'
            assert all(((b-a)&65535)>=2 for a,b in zip(changes,changes[1:])),('startup image held for fewer than two raster fields',scanouts)
            report['startup_scanouts']=scanouts
        run('mk_fight_ready');api.frames(15)
        assert num('walk_error')==0
        assert read('mk_roster',2)==bytes([1,3])
        if 'mk_front_player' in symbols:assert num('mk_front_player')==0,'MKGUYS starts player1 at FRONT_Z'
        api.screenshot(OUT/'fight-emulator.png')
        packed=np.frombuffer(api.memory('SPIRAM',num('walk_front')*65536,10240),np.uint8).reshape(128,80)
        indices=np.stack((packed>>4,packed&15),axis=-1).reshape(128,160)
        palette=np.frombuffer(read('walk_palette',16),np.uint8).astype(int)
        colors=np.stack(((palette&7)*255//7,((palette>>3)&7)*255//7,(palette>>6)*85),axis=-1).astype(np.uint8)
        Image.fromarray(colors[indices]).resize((640,512),Image.Resampling.NEAREST).save(OUT/'fight-native.png')
        report['cases'].append('Boot, selection on both pads, versus match, embedded assets only')
        print('Boot and versus selection passed',flush=True)
        def check_input_queue():
            q=api.memory('SRAM',(symbols['walk_cache']&4095)+192,36)
            report['input_queue_overruns']=q[18];report['input_queue_peak']=q[19]
            assert q[18]==0,'lost vsync input samples'
        def reset(fighter,mirror=False):
            if 'mk_clone' in symbols:write('mk_clone',[0]*24)
            if 'mk_bomb' in symbols:write('mk_bomb',[0]*22)
            if 'cast_rule' in symbols:write('cast_rule',[0]*12)
            for p in (0,1):api.command(f'CLEAR_INPUT {p}')
            # The pad latch updates in the video ISR. Flush held input before
            # clearing gameplay state, so a prior Up cannot start a new jump.
            for _ in range(3):run('mk_presented')
            write('mk_game_mode',[1]);write('mk_fighter',[fighter,fighter]);write('mk_roster',[fighter,fighter])
            write('mk_round_state',[0]);write('mk_round_tick',[0,0]);write('mk_timer',[99]);write('mk_timeout',[0])
            write('mk_camera',[48]);write('mk_x',[74,44] if mirror else [44,74]);write('mk_damage',[0]*4);write('mk_hits',[0]*4)
            for name in ['mk_strike_kind','mk_action','mk_action_tick','mk_hit_latched','mk_stance','mk_movement_step','mk_movement_tick','mk_movement_done','mk_jump_height','mk_launch_height','mk_guard_stun','mk_ending_step','mk_ending_tick','mk_ending_done','mk_blood_age','mk_skill_step','mk_skill_tick','mk_stun','native_power','mk_projectile','mk_projectile_age','motion_age','motion_total','motion_last_age','mk_running','mk_run_delay','mk_run_tick','mk_reaction','mk_react_age','mk_react_elapsed','mk_prop_ready','mk_native_jump','mk_native_y','mk_walk_tick','mk_punch_variant','mk_punch_pending','mk_combo_phase','mk_combo_outcome','mk_combo_buttons','mk_combo_last','mk_combo_node','mk_combo_hits','mk_damage_scale','mk_no_block','mk_air_chain','mk_react_blocks','react_edge']:
                if name in symbols:write(name,[0,0])
            write('attack_facing',[1,0] if mirror else [0,1]);write('native_walk_saved',[0,128,0,0] if mirror else [0,0,0,128]);write('mk_button_mode',[1,1]);write('mk_motion',[0,0]);write('oldmotion',[0,0]);write('oldfighter',[fighter,fighter]);write('mk_idle_age',[0,0]);write('previous2',[0]*4);write('corner_transfer',[0]);write('mk_no_repell',[0]);write('mk_prop_y',[0]*4)
            if 'mk_front_player' in symbols:write('mk_front_player',[0])
            write('mk_no_combos',[0]);write('mk_unthrowable',[0,0]);write('mk_react_pending',[0,0]);write('mk_dispatch_first',[0])
            write('mk_throw_owner',[0]);write('mk_throw_tick',[0])
            if 'mk_zap_stamp' in symbols:write('mk_zap_stamp',[0]*4)
            if 'mk_clone_stamp' in symbols:write('mk_clone_stamp',[0]*4)
            write('motion_history',[0]*4);write('mk_blocks',[0]*4)
            if 'mk_motion_third_age' in symbols:write('mk_motion_third_age',[0,0])
            write('shot_fraction',[0]*4);write('mk_projectile_y',[0]*4)
            write('mk_stamina',[48,48]);write('mk_command_velocity',[0]*8);write('mk_object_velocity',[0]*8);write('position_fraction',[0,0])
            write('mk_psx_fraction',[83,83]);write('mk_motion_remainder',[0]*4);write('mk_jump_fraction',[0]*4)
            if 'mk_freeze_count' in symbols:write('mk_freeze_count',[0])
            if 'freeze_pending' in symbols:write('freeze_pending',[0])
            for _ in range(3):run('mk_presented')
        if options.feature:
            report['feature']=__import__('check_'+options.feature).exercise(api,symbols,reset)
            assert report['feature'].get('passed') is True,'feature checks did not pass'
            report['missed_video_deadlines']=num('walk_missed');report['audio_underflows']=num('mk_audio_underflows')
            check_input_queue()
            assert report['missed_video_deadlines']==report['audio_underflows']==0,'feature run missed scanout/audio deadlines'
            report['passed']=True;return
        if options.rounds_only or options.music_only:
            from check_round_endings import exercise as check_round_endings
            if not options.music_only:report['rounds']=check_round_endings(api,symbols,reset,only=options.round_case)
            if options.round_case:
                report['missed_video_deadlines']=num('walk_missed');report['audio_underflows']=num('mk_audio_underflows')
                assert report['missed_video_deadlines']==report['audio_underflows']==0
                check_input_queue();report['passed']=True
                return
            report['pre_music_underflows']=num('mk_audio_underflows')
            assert report['pre_music_underflows']==0,'round-ending audio underflow'
            from check_music_loops import exercise as check_music_loops
            report['music_loops']=check_music_loops(api,symbols,reset)
            report['post_music_underflows']=num('mk_audio_underflows')
            assert report['post_music_underflows']==0,'music-producer audio underflow'
            def audio_diag(label):report.setdefault('frontend_audio',[]).append(dict(at=label,flags=[num('mk_audio_underflows'),num('audio_music_underruns'),*read('audio_sfx_underruns',2)]))
            reset(1);audio_diag('before pause')
            api.command('SET_INPUT 0 8 120');run('mk_pause_ready');audio_diag('pause opened')
            api.command('CLEAR_INPUT 0');api.frames(3)
            press(32);press(32);assert num('mk_pause_choice')==2;audio_diag('pause title selected')
            api.command('SET_INPUT 0 256 120');run('mk_title_ready');audio_diag('title shown')
            api.command('CLEAR_INPUT 0');api.frames(3);audio_diag('title waiting')
            assert num('mk_front_state')==1 and num('mk_music')==10
            assert read('walk_palette',16)==front[10496:10512]
            assert api.memory('SPIRAM',61*65536,10240)==front[10512:20752]
            api.command('SET_INPUT 0 8 120');run('mk_front_ready');audio_diag('selection shown')
            api.command('CLEAR_INPUT 0');api.frames(3);audio_diag('selection waiting')
            assert num('mk_front_state')==2 and read('walk_palette',16)==front[:16]
            report['cases'].append('Pause returns to native title; pad 1 Start restores selection palette')
            report['missed_video_deadlines']=num('walk_missed');report['audio_underflows']=num('mk_audio_underflows')
            assert report['missed_video_deadlines']==report['audio_underflows']==0
            check_input_queue();report['passed']=True
            return
        if options.palette_only:
            from check_palette import exercise as check_palette
            report['palette']=check_palette(api,symbols,reset)
            report['missed_video_deadlines']=num('walk_missed');report['audio_underflows']=num('mk_audio_underflows')
            assert report['missed_video_deadlines']==report['audio_underflows']==0
            check_input_queue();report['passed']=True
            return
        if options.world_only:
            from check_world import exercise as check_world
            report['world']=check_world(api,symbols,reset)
            report['missed_video_deadlines']=num('walk_missed');report['audio_underflows']=num('mk_audio_underflows')
            assert report['missed_video_deadlines']==report['audio_underflows']==0
            check_input_queue();report['passed']=True
            return
        if options.casts_only:
            from check_casts import exercise as check_casts
            report['casts']=check_casts(api,symbols,reset,only=options.cast_case)
            report['missed_video_deadlines']=num('walk_missed');report['audio_underflows']=num('mk_audio_underflows')
            assert report['missed_video_deadlines']==report['audio_underflows']==0
            check_input_queue();report['passed']=True
            return
        if options.air_combos_only:
            from check_air_combos import exercise as check_air_combos
            report['air_combos']=check_air_combos(api,symbols,reset,only=options.air_combo_case)
            report['missed_video_deadlines']=num('walk_missed');report['audio_underflows']=num('mk_audio_underflows')
            assert report['missed_video_deadlines']==report['audio_underflows']==0
            check_input_queue();report['passed']=True
            return
        if options.landing_only:
            from check_landing import exercise as check_landing
            report['landing']=check_landing(api,symbols,reset,only=options.landing_case)
            report['missed_video_deadlines']=num('walk_missed');report['audio_underflows']=num('mk_audio_underflows')
            assert report['missed_video_deadlines']==report['audio_underflows']==0
            check_input_queue();report['passed']=True
            return
        if options.punches_only:
            from check_punches import exercise as check_punches
            report['punches']=check_punches(api,symbols,reset,only=options.punch_case)
            report['missed_video_deadlines']=num('walk_missed');report['audio_underflows']=num('mk_audio_underflows')
            assert report['missed_video_deadlines']==report['audio_underflows']==0
            check_input_queue();report['passed']=True
            return
        if options.clock_only:
            from check_clock import exercise as check_clock
            report['clock']=check_clock(api,symbols,reset)
            report['missed_video_deadlines']=num('walk_missed');report['audio_underflows']=num('mk_audio_underflows')
            assert report['missed_video_deadlines']==report['audio_underflows']==0
            check_input_queue();report['passed']=True
            return
        if options.input_timing_only:
            if options.input_timing_case=='cancels':
                from check_punch_cancels import exercise as check_input_timing
            else:
                from check_input_timing import exercise as check_input_timing
            report['input_timing']=check_input_timing(api,symbols,reset)
            report['missed_video_deadlines']=num('walk_missed');report['audio_underflows']=num('mk_audio_underflows')
            assert report['missed_video_deadlines']==report['audio_underflows']==0
            check_input_queue();report['passed']=True
            return
        if options.native_world_only:
            from check_native_world import exercise as check_native_world
            report['native_world']=check_native_world(api,symbols)
            report['missed_video_deadlines']=num('walk_missed');report['audio_underflows']=num('mk_audio_underflows')
            assert report['missed_video_deadlines']==report['audio_underflows']==0
            check_input_queue();report['passed']=True
            return
        if options.corner_juggle_only:
            from check_corner_juggle import exercise as check_corner_juggle
            report['corner_juggle']=check_corner_juggle(api,symbols,reset)
            report['missed_video_deadlines']=num('walk_missed');report['audio_underflows']=num('mk_audio_underflows')
            assert report['missed_video_deadlines']==report['audio_underflows']==0
            check_input_queue();report['passed']=True
            return
        if options.combos_only:
            from check_combos import exercise as check_combos
            report['combos']=check_combos(api,symbols,reset,only=options.combo_case)
            report['missed_video_deadlines']=num('walk_missed');report['audio_underflows']=num('mk_audio_underflows')
            assert report['missed_video_deadlines']==report['audio_underflows']==0
            check_input_queue()
            report['passed']=True
            return
        if options.throws_only:
            from check_throws import exercise as check_throws
            report['throws']=check_throws(api,symbols,reset,only=options.throw_case,only_fighter=options.native_fighter)
            report['missed_video_deadlines']=num('walk_missed');report['audio_underflows']=num('mk_audio_underflows')
            assert report['missed_video_deadlines']==report['audio_underflows']==0
            check_input_queue()
            report['passed']=True
            return
        if options.movement_only or not any((options.specials_only,options.input_run_only,options.combat_only,options.native_only,options.extended_only,options.actions_only)):
            from check_movement import exercise as check_movement
            if options.movement_case=='interactions':
                from check_movement import interactions as check_movement
            report['movement']=check_movement(api,symbols,reset)
            if not options.movement_only:
                from check_movement import interactions
                report['movement']['cases']+=interactions(api,symbols,reset)['cases']
            if options.movement_only:
                report['missed_video_deadlines']=num('walk_missed');report['audio_underflows']=num('mk_audio_underflows')
                assert report['missed_video_deadlines']==report['audio_underflows']==0
                check_input_queue();report['passed']=True
                return
        if not options.specials_only and not options.combat_only and not options.native_only and not options.extended_only and not options.actions_only:
            from check_input_run import exercise as check_input_run
            report['input_run']=check_input_run(api,symbols,reset)
        if not options.specials_only and not options.input_run_only and not options.combat_only and not options.extended_only and not options.actions_only:
            from check_native import exercise as check_native
            report['native']=check_native(api,symbols,reset,getup_case=options.getup_case,only_fighter=-62 if options.native_case=='paired-fractions' else -61 if options.native_case=='paired-pictures' else -60 if options.native_case=='object-flag-throws' else -59 if options.native_case=='paired-projectile' else -58 if options.native_case=='object-flags' else -57 if options.native_case=='air-slam-edges' else -56 if options.native_case=='air-slam-smoke' else -55 if options.native_case=='air-slam' else -54 if options.native_case=='clone-edges' else -53 if options.native_case=='clone' else -52 if options.native_case=='clone-view' else -51 if options.native_case=='sky-ice-worlds' else -50 if options.native_case=='sky-ice-pixels' else -49 if options.native_case=='sky-ice-edges' else -48 if options.native_case=='sky-ice' else -47 if options.native_case=='projectile-clipping' else -46 if options.native_case=='presentation' else -45 if options.native_case=='cast-reentry' else -44 if options.native_case=='air-cast-pixels' else -43 if options.native_case=='air-cast-edges' else -42 if options.native_case=='air-cast' else -41 if options.native_case=='liu-bike-edges' else -40 if options.native_case=='liu-bike' else -39 if options.native_case=='priority' else -38 if options.native_case=='kano-rules' else -37 if options.native_case=='button-clock' else -36 if options.native_case=='collapse' else -35 if options.native_case=='nocol-casts' else -34 if options.native_case=='leg-ko' else -33 if options.native_case=='leg-edges' else -32 if options.native_case=='leg' else -31 if options.native_case=='bike-edges' else -30 if options.native_case=='bike' else -29 if options.native_case=='third-age' else -28 if options.native_case=='combo-flight' else -27 if options.native_case=='combo-airborne' else -26 if options.native_case=='height-ground' else -25 if options.native_case=='height' else -24 if options.native_case=='cap-eligibility' else -23 if options.native_case=='cap-ground' else -22 if options.native_case=='uppercut-wait' else -21 if options.native_case=='return-guard' else -20 if options.native_case=='terminal-dispatch' else -19 if options.native_case=='normal-return' else -18 if options.native_case=='swipe-interrupts' else -17 if options.native_case=='swipe-pixels' else -16 if options.native_case=='swipe' else -15 if options.native_case=='block-exit' else -14 if options.native_case=='ken' else -13 if options.native_case=='velocity' else -12 if options.native_case=='render' else -11 if options.native_case=='motion' else -10 if options.native_case=='getup' else -9 if options.native_case=='run' else -8 if options.native_case=='protection' else -7 if options.native_case=='dispatch' else -6 if options.native_case=='reaction' else -5 if options.native_case=='damage' else -4 if options.native_case=='controls' else -3 if options.native_case=='ground' else -2 if options.native_case=='idle' else -1 if options.native_case=='rules' else 0 if options.native_case=='clip' else options.native_fighter)
        if not options.specials_only and not options.input_run_only and not options.native_only and not options.extended_only and not options.actions_only:
            from check_combat import exercise as check_combat
            report['combat']=check_combat(api,symbols,reset,edges_only=options.combat_case=='edges')
        for fighter in (() if options.specials_only or options.input_run_only or options.combat_only or options.native_only or options.extended_only or options.actions_only else (1,2,3,5,6)):
            for mirror in (False,True):
                for key,expected in [(2,14),(1,15),(512,17),(256,18),(34,11),(544,9),(288,10),((128 if mirror else 64)|512,21)]:
                    reset(fighter,mirror)
                    # ROBO1's uppercut box starts 60 out, not 81: it needs the close spacing too.
                    if key in (544,288) or key==34 and fighter==6:
                        write('mk_x',[64,44] if mirror else [44,64])
                    if key in (34,544,288):
                        scene.duck(lambda:run('mk_simulated'))
                    api.command(f'SET_INPUT 0 {key} 120')
                    pictures=Pictures(OUT);seen=set()
                    for _ in range(12):
                        run('mk_presented');seen.add(pictures.shown(scene))
                    if expected in (14,15):
                        punches=json.loads((OUT/'punches.json').read_text())['fighters'][pictures.slots[fighter]]['programs']
                        allowed={pose for program in punches[expected-14::2] for pose in program['frames'] if pose<512}
                        allowed.update(pictures.animation(fighter,48)) # Native close elbow.
                    else:allowed=set(pictures.animation(fighter,40+{17:2,18:3,11:4,21:5,9:6,10:7}[expected]))
                    assert seen&allowed,(fighter,mirror,key,expected,seen,list(read('mk_x',2)))
                    assert num('mk_hits',2)>0,(fighter,mirror,key,'no contact')
                report['cases'].append(f'Fighter {fighter}: eight normals, facing {int(mirror)}')
            print(f'Normals passed for fighter {fighter}',flush=True)
        from check_specials import exercise
        if not options.input_run_only and not options.combat_only and not options.native_only and not options.extended_only and not options.actions_only:
            report['specials']=exercise(api,symbols,reset,only=options.special_case)
        if not any((options.specials_only,options.input_run_only,options.combat_only,options.native_only,options.actions_only)):
            from check_extended import exercise as check_extended
            report['extended']=check_extended(api,symbols,reset)
        if not any((options.specials_only,options.input_run_only,options.combat_only,options.native_only,options.extended_only)):
            from check_actions import exercise as check_actions
            report['actions']=check_actions(api,symbols,reset,only=options.action_case)
        reset(1)
        api.command('SET_INPUT 0 16 120');api.frames(15)
        assert num('mk_jump_height')>0,('jump',list(read('mk_action',2)),list(read('mk_stance',2)))
        press(8);assert num('mk_paused')==1, 'pause did not open'
        report['before_common_pause_audio']=[num('audio_music_underruns'),*read('audio_sfx_underruns',2)]
        run('mk_pause_ready')
        if options.native_only and options.native_case=='render':
            paused_logic=num('mk_game_ticks',2);api.frames(270)
            assert num('mk_game_ticks',2)==paused_logic,'long pause advanced gameplay'
            report['long_pause_fields']=270
        press(1);assert num('mk_paused')==0, 'pause did not close'
        if options.native_only and options.native_case=='render':
            scanouts=[]
            for _ in range(16):
                run('walk_video');run('walk_line');regs=api.command('READ_REGS')['regs']
                assert regs[8]==128 and regs[3] in (61,62),'resume did not restore fight scanout'
                scanouts.append(dict(field=num('vsync_counter',2),bank=regs[3]))
            changes=[b['field'] for a,b in zip(scanouts,scanouts[1:]) if a['bank']!=b['bank']]
            assert len(changes)>2 and all(((b-a)&65535)>=2 for a,b in zip(changes,changes[1:])),('short image after long pause',scanouts)
            report['resume_scanouts']=scanouts
        report['cases'].append('Jump and pause/resume')
        report['after_common_pause_audio']=[num('audio_music_underruns'),*read('audio_sfx_underruns',2)]
        api.frames(90)
        report['after_common_idle_audio']=[num('audio_music_underruns'),*read('audio_sfx_underruns',2)]
        run('mk_presented');start=api.command('READ_REGS')['cycle']
        for _ in range(30):run('mk_presented')
        stop=api.command('READ_REGS')['cycle']
        report['idle_updates_per_second']=30*28636360/(stop-start)
        report['missed_video_deadlines']=num('walk_missed')
        report['audio_underflows']=num('mk_audio_underflows')
        assert report['missed_video_deadlines']==0
        assert report['audio_underflows']==0
        check_input_queue()
        report['passed']=True
    finally:
        if api and stack_guard is not None:
            try:
                report['stack_probe']=api.command('STACK_PROBE STATUS')
                report['stack_watch']=api.command('WATCH HIT')
                report['stack_guard_bytes']=16
                report['stack_guard_ok']=api.memory('SRAM',stack_guard,16)==bytes([165])*16
                report['stack_reserve_ok']=not report['stack_watch']['hit'] and (not report['stack_probe']['enabled'] or report['stack_probe']['minimum_sp']>=stack_guard+15)
                if options.diagnostic_program or options.stack_probe:
                    report['stack_probe_required']=True
                    report['stack_reserve_ok'] = report['stack_reserve_ok'] and bool(report['stack_probe']['enabled']) and report['stack_probe']['instructions']>0
                if report['passed'] and not (report['stack_guard_ok'] and report['stack_reserve_ok']):
                    report['passed']=False
                    stack_error=AssertionError(('stack reserve violated',report['stack_probe'],stack_guard))
            except (OSError,RuntimeError) as error:
                if report['passed']:report['passed']=False;stack_error=error
        if api and 'mk_deadline_work' in symbols:
            try:report['last_deadline_work']=num('mk_deadline_work')
            except (OSError,RuntimeError):pass
        (options.report or OUT/('clock-checks.json' if options.clock_only else ('punch-cancel-checks.json' if options.input_timing_case else 'input-timing-checks.json') if options.input_timing_only else 'native-world-checks.json' if options.native_world_only else 'corner-juggle-checks.json' if options.corner_juggle_only else 'frontend-checks.json' if options.frontend_only else 'music-checks.json' if options.music_only else ('round-'+options.round_case+'-checks.json' if options.round_case else 'round-checks.json') if options.rounds_only else 'palette-checks.json' if options.palette_only else 'world-checks.json' if options.world_only else ('cast-'+options.cast_case+'-checks.json' if options.cast_case else 'cast-checks.json') if options.casts_only else ('air-combo-'+options.air_combo_case+'-checks.json' if options.air_combo_case else 'air-combo-checks.json') if options.air_combos_only else ('landing-'+options.landing_case+'-checks.json' if options.landing_case else 'landing-checks.json') if options.landing_only else 'punch-checks.json' if options.punches_only and not options.punch_case else 'punch-'+options.punch_case+'-checks.json' if options.punches_only else ('combo-'+options.combo_case+'-checks.json' if options.combo_case else 'combo-checks.json') if options.combos_only else 'throw-release-checks.json' if options.throw_case=='release' else 'throw-phase-checks.json' if options.throw_case=='phases' else 'throw-smoke-checks.json' if options.throw_case=='smoke' else 'throw-edge-checks.json' if options.throw_case=='edges' else 'throw-checks.json' if options.throws_only else 'movement-interaction-checks.json' if options.movement_case=='interactions' else 'movement-checks.json' if options.movement_only else ('actions-'+options.action_case+'-checks.json' if options.action_case else 'actions-checks.json') if options.actions_only else 'extended-checks.json' if options.extended_only else ('getup-'+options.getup_case+'-checks.json' if options.getup_case else 'getup-checks.json') if options.native_only and options.native_case=='getup' else 'block-exit-checks.json' if options.native_only and options.native_case=='block-exit' else 'ken-cancels-checks.json' if options.native_only and options.native_case=='ken' else 'velocity-checks.json' if options.native_only and options.native_case=='velocity' else 'render-checks.json' if options.native_only and options.native_case=='render' else 'motion-detail-checks.json' if options.native_only and options.native_case=='motion' else 'native-run-checks.json' if options.native_only and options.native_case=='run' else 'protection-checks.json' if options.native_only and options.native_case=='protection' else 'dispatch-checks.json' if options.native_only and options.native_case=='dispatch' else 'reaction-phase-checks.json' if options.native_only and options.native_case=='reaction' else 'damage-freeze-checks.json' if options.native_only and options.native_case=='damage' else 'ground-control-checks.json' if options.native_only and options.native_case=='controls' else 'ground-checks.json' if options.native_only and options.native_case=='ground' else 'idle-checks.json' if options.native_only and options.native_case=='idle' else 'normal-data-checks.json' if options.native_only and options.native_case=='rules' else 'native-checks.json' if options.native_only else 'combat-checks.json' if options.combat_only else 'input-run-checks.json' if options.input_run_only else 'special-checks.json' if options.specials_only else 'checks.json')).write_text(json.dumps(report,indent=2)+'\n')
        if api:api.close()
        proc.terminate()
        try:proc.wait(timeout=5)
        except subprocess.TimeoutExpired:proc.kill();proc.wait()
        log.close()
        if stack_error:raise stack_error
    summary=dict(report)
    for key in ('input_run','native','combat','specials','extended','actions'):
        if key in summary:summary[key]={k:len(v) if k=='cases' else v for k,v in summary[key].items()}
    print(json.dumps(summary,indent=2))
if __name__=='__main__':main()
