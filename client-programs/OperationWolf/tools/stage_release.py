"""Stage a single-UZE release only after matching gameplay/timing evidence."""
import argparse,hashlib,json,shutil,struct,tarfile,zlib
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/port'

def main():
 p=argparse.ArgumentParser();p.add_argument('--source-tree',type=Path,required=True)
 p.add_argument('--preview-dir',type=Path,default=ROOT/'build/title-preview')
 p.add_argument('--verify-only',action='store_true',help='Check evidence without rewriting a staged release');args=p.parse_args()
 uze=(ROOT/'default/OPWOLF.UZE').read_bytes();digest=hashlib.sha256(uze).hexdigest()
 meta=json.loads((ROOT/'official-rom.json').read_text());build=json.loads((OUT/'build.json').read_text())
 assert build['uze_sha256']==digest and build['package_verified']
 size=struct.unpack_from('<I',uze,8)[0];program=uze[512:512+size]
 assert struct.unpack_from('<I',uze,334)[0]==zlib.crc32(program)&0xffffffff
 assert uze[512+size:61952]==b'\xff'*(61440-size)
 assert uze[61952:]==(OUT/'WOLF.DAT').read_bytes()
 assert b'UZROMID1'+meta['room_rom_id'].encode()+struct.pack('<I',meta['build']) in program
 suite=json.loads((ROOT/'build/release-checks'/str(meta['build'])/'checks.json').read_text())
 assert suite['status']=='passed' and suite['uze_sha256']==digest
 assert len(suite['emulator_sha256'])==64
 assert len(suite['checks'])>=63 and all(c['status']=='passed'for c in suite['checks'])
 source_rebuild=json.loads((ROOT/'build/presentation/source-rebuild.json').read_text())
 assert source_rebuild['status']=='passed' and source_rebuild['uze_sha256']==source_rebuild['source_uze_sha256']==digest
 assert source_rebuild['clean_assets_regenerated']
 assert not (args.source_tree/'assets/Operation Wolf (U) [!].sms').exists()
 reports={'release-suite.json':suite,'source-rebuild.json':source_rebuild}
 names=['network-mouse-checks','controller-timing-checks','mode-menu-checks','retry-graphics-checks','spi-timing-checks','vertical-uart-checks','network-lifecycle-checks','storage-checks','checks','hybrid-video-checks','raster-checks','cursor-checks','assembly-input-checks',
        'campaign-sprite-checks','campaign-avr-checks','campaign-clear-avr-checks','network-checks','endurance-checks','mouse-performance','audio-checks','audio-timing-checks','audio-synthesis-checks','audio-combat-checks','transition-audio-checks','death-debug-checks','warning-reference-checks','presentation-checks','pause-continue-checks','controls-checks','options-checks','attract-checks','ambush-checks','ambush-performance',
        'coproc-audio-checks','coproc-performance','transition-audio-enhanced-checks','retry-graphics-enhanced-checks','native-redraw-checks','scenery-checks','atlas-address-checks','scenery-geometry-checks','supplies-checks','scanout-flow-checks']
 for name in names:
  report=json.loads((OUT/(name+'.json')).read_text())
  assert report['uze_sha256']==digest and report['status']=='passed',name
  reports[name+'.json']=report
 supplies=reports['supplies-checks.json']
 assert supplies['player_modes']==[1,2,3] and supplies['independent_quantities']
 assert supplies['bitmap_edge_margin_pixels']>=8 and supplies['blank_hud_cells_each_edge']>=2
 assert supplies['no_video_misses_or_lost_inputs']
 flow=reports['scanout-flow-checks.json']
 assert flow['cases']==2048 and flow['service_cycles']==72 and flow['zero_register_restored']
 assert flow['pause_only'] and flow['queued_second_byte_cases']==512 and flow['sync_pin_untouched']
 idle=flow['foreground_idle_poll'];assert idle['guard_cases']==768 and max(idle['idle_cycles_by_timer_low'].values())<=93
 assert idle['retry_wraparound_tested'] and idle['nonempty_rx_tx_and_faults_use_full_path']
 assert idle['pending_timeout_after_retry_cases']==8 and idle['pending_timeout_ms']==5000
 scenery=reports['scenery-checks.json']
 assert len(scenery['regions'])==32 and all(r['pixel_changed']for r in scenery['regions'])
 assert scenery['committed_grenade'] and scenery['empty_gun_cannot_break_scenery']
 assert scenery['front_buffer_untouched_until_publication']
 assert len(scenery['committed_shots'])==4 and scenery['static_combat_state_unchanged']
 assert reports['atlas-address-checks.json']['cases']==3072
 assert reports['scenery-geometry-checks.json']['cases']==1024
 assert reports['scenery-geometry-checks.json']['ambush_excluded']
 assert reports['network-checks.json']['confirmed_weapon_scenery_pixels_match']
 assert reports['network-checks.json']['emulator_sha256']==suite['emulator_sha256']
 scenery_cadence=json.loads((OUT/'frame-intervals/3-3-mouse2-enhanced-scenery/intervals.json').read_text())
 assert scenery_cadence['uze_sha256']==digest and scenery_cadence['scenery_queue_stress_fixture']
 assert scenery_cadence['scenery_queue_drained'] and scenery_cadence['status']=='passed'
 assert set(scenery_cadence['interval_histogram_fields'])=={'2'} and not scenery_cadence['late_pictures']
 reports['frame-intervals-scenery.json']=scenery_cadence
 timing=json.loads((OUT/'campaign-performance.json').read_text())
 assert timing['uze_sha256']==digest and timing['target_met'] and len(timing['windows'])==12
 reports['campaign-performance.json']=timing
 campaign=json.loads((OUT/'campaign-checks.json').read_text())
 native_source=hashlib.sha256(b''.join((ROOT/p).read_bytes()for p in ('src/game.c','src/game.h','build/port/game_native.inc','build/port/game_rom.inc','build/port/game_initial.h','build/port/game_stages.h'))).hexdigest()
 assert campaign['status']=='passed'and campaign['native_source_sha256']==native_source
 assert len(campaign['missions'])==6 and all(c['original_quota_clear']for c in campaign['missions'])
 reports['campaign-reference-checks.json']=campaign
 for name in ('campaign-performance.json','endurance-checks.json','mouse-performance.json','ambush-performance.json'):
  for window in reports[name]['windows']:
   assert window['constant_30_met'] and window['late_pictures']==0,(name,window)
   assert window['fields']==window['source_ticks']==2*window['world_updates_30_hz']
   assert window['audio_frames_60_hz']==window['fields'] and window['audio_underruns']==0
 assert len(reports['endurance-checks.json']['windows'])==12
 assert all(w['active_combat_fields']==1800 for w in reports['endurance-checks.json']['windows'])
 assert {w['physical_mouse_ports'] for w in reports['mouse-performance.json']['windows']}=={1,2,3}
 assert len(reports['campaign-sprite-checks.json']['cases'])==35
 assert reports['native-redraw-checks.json']['enemy_atlases']==21
 assert reports['native-redraw-checks.json']['protected_civilian_and_shared_pieces']==450
 assert reports['native-redraw-checks.json']['built_native_payload_verified']
 assert reports['native-redraw-checks.json']['original_vehicle_and_guard_piece_instances']==691
 assert len(reports['native-redraw-checks.json']['connected_walking_poses'])==12
 sort=reports['campaign-sprite-checks.json']['native_sort']
 assert sort['status']=='passed' and sort['uze_sha256']==digest and sort['cases']>=780 and sort['extra_sram_bytes']==0
 combined=reports['network-mouse-checks.json']
 assert len(combined['cases'])==3
 expected=[((1,2),(0,1)),((2,1),(1,0)),((3,3),(0,1))]
 for case,(masks,owners) in zip(combined['cases'],expected):
  assert case['status']=='passed' and case['uze_sha256']==digest and case['emulator_sha256']==suite['emulator_sha256']
  workloads=[case['physical_mouse_workload']]
  if owners==(1,0):workloads.append(case['physical_mouse_repeat_workload'])
  for workload in workloads:
   assert workload['fields_per_console']>=600
   running=workload['free_running_all_mouse_check'];assert running['no_per_field_debugger_stops']
   assert running['synchronized_peer_boundaries']
   assert running.get('counters_sampled_before_pausing')
   assert running.get('no_per_field_debugger_reads') and running['steady_observation_wall_seconds_minimum']>=6
   assert running['observation_fields_minimum']>=300 and running['observation_timeout_seconds']<=30
   assert len(running['windows'])==2
   assert running['resume_clock_settle_fields_minimum']>=60
   assert len(running['resume_clock_settle_deltas'])==2
   assert all(d['wolf_fields']>=60 and d['wolf_late_draws']==0 for d in running['resume_clock_settle_deltas'])
   for r in running['windows']:
    d=r['deltas'];assert d['wolf_fields']>=300 and d['wolf_late_draws']==0
    assert d['wolf_net_frame']>=d['wolf_fields']*19//20
    assert abs(d['wolf_audio_frames']-d['wolf_fields'])<=1
    assert abs(2*d['wolf_presented']-d['wolf_fields'])<=2
   assert workload['measurement_driver_sha256']==hashlib.sha256((ROOT/'tools/check_network_mouse.py').read_bytes()).hexdigest()
   assert not workload['simulation_memory_writes_during_measurement']
   assert workload['initial_resource_refill_fixture'] and workload['post_workload_matching_game_states']>=52
   assert len(workload['windows'])==2
   for i,w in enumerate(workload['windows']):
    assert w['mouse_ports']==masks[i]and w['local_port']==owners[i]
    assert w['active_combat_fields']==w['deltas']['wolf_fields']>=600
    assert set(w['interval_histogram_fields'])=={'2'}and w['deltas']['wolf_late_draws']==0
    assert w['visible_pictures']>=w['deltas']['wolf_fields']//2-1
    assert w['deltas']['wolf_audio_frames']==w['deltas']['wolf_fields']
    assert w['deltas']['wolf_net_frame']>=w['deltas']['wolf_fields']*19//20
    assert not(w['audio_underruns']or w['raster_misses']or w['lost_input_fields']or w['uart_faults']or w['SD_reads'])
 proofs={case.get('qualification_provenance_sha256')for case in combined['cases']}
 if proofs!={None}:
  assert None not in proofs and len(proofs)==1
  text=(OUT/'network-qualification-provenance.json').read_text()
  assert hashlib.sha256(text.encode()).hexdigest()==next(iter(proofs))
  provenance=json.loads(text);assert provenance['status']=='passed'and provenance['uze_sha256']==digest
  assert provenance['emulator_sha256']==suite['emulator_sha256']
  assert provenance['measurement_driver_sha256']==hashlib.sha256((ROOT/'tools/check_network_mouse.py').read_bytes()).hexdigest()
  reports['network-qualification-provenance.json']=provenance
 continuous=combined['cases'][2]['physical_mouse_workload']['free_running_all_mouse_check']
 assert continuous['no_per_field_debugger_stops']and len(continuous['windows'])==2
 assert all(w['deltas']['wolf_fields']>=300 and w['deltas']['wolf_late_draws']==0 for w in continuous['windows'])

 ambush=reports['ambush-checks.json']
 assert len(ambush['source_cases'])==2 and all(c['original_quota_clear']and c['return_to_same_mission']for c in ambush['source_cases'])
 assert len(ambush['avr_cases'])==4 and all(c['input_samples']>=400 and c['normal_atlas_restored']and c['resource_snapshot_after_sample_return']for c in ambush['avr_cases'])
 assert ambush['avr_retry']['second_defeat_ends_game']
 assert len(reports['ambush-performance.json']['windows'])==5
 assert all(w['active_combat_fields']==1800 for w in reports['ambush-performance.json']['windows'])
 assert len(reports['campaign-avr-checks.json']['cases'])==12
 assert all(c['input_samples']>=400 for c in reports['campaign-avr-checks.json']['cases'])
 clears=reports['campaign-clear-avr-checks.json']['cases']
 assert len(clears)==12 and {(c['stage'],c['players'])for c in clears}=={(s,p)for s in range(6)for p in (1,3)}
 for c in clears:
  assert c['original_quota_clear']and c['resource_refill_fixture']and c['absolute_auto_aim_fixture']
  assert c['source_rom_compared']==(c['players']==1)and 2*c['committed_intervals_compared']==c['input_samples']
  assert not any(c['counters'].values())
  assert c['counter_start']['wolf_audio_underruns']==0
 assert all(any(p[0]and p[2]for p in c['phases'])for c in clears if c['stage']==1)
 assert all(any(p[3]==2 for p in c['phases'])for c in clears if c['stage']in (4,5))
 assert all(c['escaped']for c in clears if c['stage']==5)
 presentation=reports['presentation-checks.json']
 assert len(presentation['mission_transitions'])==5 and len(presentation['rescue_outcomes'])==6
 assert set(presentation['intro_visible_picture_intervals_fields'])=={'2'} and not presentation['intro_playback_SD_reads']
 assert presentation['explicit_coop_through_briefing'] and presentation['failed_camp_ends_game']
 assert presentation['full_health_on_all_mission_transitions']
 assert reports['controls-checks.json']['original_default_unchanged'] and reports['controls-checks.json']['fractional_mouse_motion_preserved']
 assert reports['controls-checks.json']['select_with_fire_ignores_sprite_history_menu_alias']
 assert reports['controls-checks.json']['sprite_history_alias_masks']==[36,37,40]
 assert reports['controls-checks.json']['local_intro_load_completed']
 attract=reports['attract-checks.json']
 assert attract['source']['title_idle_calls']==1280 and attract['source']['attract_calls']==1025
 assert attract['no_automatic_attract'] and attract['chooser_hold_fields']>=1800
 assert attract['no_world_or_pending_game_state_changes']and attract['fresh_second_port_fire_starts_solo']
 assert reports['mode-menu-checks.json']['pads']['all_six_settings']
 assert len(reports['retry-graphics-checks.json']['cases'])==2
 assert len(reports['controller-timing-checks.json']['cases'])==48
 options=reports['options-checks.json']
 assert options['source']['timeout_fields']==2048 and options['pads']['original_port_default_unchanged']
 assert options['pads']['all_six_settings']and len(options['mouse_cases'])==2
 network=reports['network-checks.json']
 assert network['presentation_loads_advanced_with_both_peers_running']
 assert network['confirmed_pause_freezes_pending_state_and_other_seat_resumes']
 assert network['title_online_selection_and_speed_metadata'] and network['full_health_on_campaign_transitions']
 assert network['local_setup_before_matchmaking'] and network['network_profiles_agree_after_pairing']and network['options_settings_do_not_advance_world']
 assert network['online_game_over_closes_room_and_returns_local_chooser']
 assert network['post_online_game_over_local_setup_usable'] and network['missing_remote_input_stalls_simulation']
 assert network['clean_room_cancel_and_warm_rejoin']
 assert len(network['confirmed_ambush_variants'])==2
 assert reports['pause-continue-checks.json']['statistics_match_sms']
 assert network['confirmed_retry_presentation'] and network['confirmed_ending_and_replay_presentation']
 assert reports['audio-checks.json']['cue_count']==35 and reports['audio-checks.json']['actual_avr_decoder_frames']>=5000
 assert reports['audio-checks.json']['title_underruns']==0
 transition=reports['transition-audio-checks.json']
 assert transition['cold_title_underruns']==0 and [c['card']for c in transition['checks']]==[36,0,36,1]
 assert all(c['load_consumer_muted']and c['quiet_frame_before_resume']and not c['audio_underruns']for c in transition['checks'])
 assert reports['audio-timing-checks.json']['hsync_total_cycles']==214 and reports['audio-timing-checks.json']['eq_total_cycles']==151
 assert reports['audio-timing-checks.json']['uart_serviced_during_vertical_sync']
 assert reports['vertical-uart-checks.json']['zero_register_preserved'] and reports['vertical-uart-checks.json']['nonzero_ring_indices']
 assert reports['hybrid-video-checks.json']['nonzero_uart_ring_indices']
 assert reports['audio-synthesis-checks.json']['mixed_sample_and_phase_cases']==48
 assert network['completed_gameplay_states_compared']>=500 and len(network['campaign_transitions'])==5
 assert network['online_visible_cadence']['picture_intervals_fields']==2 and network['uart_faults']==[0,0]
 cadence=json.loads((OUT/'frame-intervals/3-3/intervals.json').read_text())
 assert cadence['uze_sha256']==digest and cadence['status']=='passed' and cadence['fields']>=1200
 assert set(cadence['interval_histogram_fields'])=={'2'} and cadence['late_pictures']==0
 assert cadence['pictures']>=cadence['fields']//2-1
 reports['frame-intervals.json']=cadence
 mouse_cadence=json.loads((OUT/'frame-intervals/3-3-mouse2/intervals.json').read_text())
 assert mouse_cadence['uze_sha256']==digest and mouse_cadence['status']=='passed' and mouse_cadence['fields']>=1200
 assert mouse_cadence['physical_mouse_ports']==2 and set(mouse_cadence['interval_histogram_fields'])=={'2'}
 assert mouse_cadence['late_pictures']==0 and mouse_cadence['pictures']>=mouse_cadence['fields']//2-1
 reports['frame-intervals-p2-mouse.json']=mouse_cadence
 for variant,ports in ((0,0),(1,2)):
  suffix='-mouse2'if ports else ''
  cadence=json.loads((OUT/f'frame-intervals/ambush-{variant}-3{suffix}/intervals.json').read_text())
  assert cadence['uze_sha256']==digest and cadence['status']=='passed'and cadence['fields']>=1200
  assert cadence['physical_mouse_ports']==ports and set(cadence['interval_histogram_fields'])=={'2'}
  assert cadence['late_pictures']==0 and cadence['pictures']>=cadence['fields']//2-1
  reports[f'frame-intervals-ambush-{variant}.json']=cadence
 enhanced=reports['coproc-performance.json']
 cp=reports['coproc-audio-checks.json']
 assert cp['irq_cases']==1728 and cp['packet_cases']==160 and cp['frontend_math_cases']==1200
 assert [c['backend']for c in cp['playback']]==[2,1]
 assert cp['playback'][1]['bootstrap_write_baud']==3579545 and cp['playback'][1]['pcm_baud']==275350
 assert cp['playback'][1]['dropped_reply_native_fallback']
 assert cp['playback'][1]['capability_frame_validated_before_baud_switch']
 assert reports['transition-audio-enhanced-checks.json']['enhanced_audio']
 assert len(reports['retry-graphics-enhanced-checks.json']['cases'])==2
 assert len(enhanced['windows'])==19 and enhanced['observed_untouched_stack_margin_bytes']>=128
 for w in enhanced['windows']:
  assert w['enhanced_audio'] and w['constant_30_met'] and w['fields']==1800
  assert not w['late_pictures'] and not w['audio_underruns'] and w['audio_frames_60_hz']==1800
 for name in ('3-3','3-3-mouse2','3-3-mouse3','ambush-1-3-mouse2'):
  cadence=json.loads((OUT/f'frame-intervals/{name}-enhanced/intervals.json').read_text())
  assert cadence['uze_sha256']==digest and cadence['status']=='passed' and cadence['fields']>=1200
  assert cadence['enhanced_audio'] and set(cadence['interval_histogram_fields'])=={'2'}
  assert cadence['late_pictures']==0 and cadence['pictures']>=cadence['fields']//2-1
  reports['frame-intervals-'+name+'-enhanced.json']=cadence
 for item in json.loads((ROOT/'src/asm/reference_import.json').read_text())['imported_controls']:
  assert hashlib.sha256((ROOT/item['reference']).read_bytes()).hexdigest()==item['reference_sha256']
 assert (args.source_tree/'default/OPWOLF.UZE').read_bytes()==uze,'Clean source build differs'
 if args.verify_only:
  print(json.dumps({'status':'passed','sha256':digest,'checks':len(reports),'staged_release_unchanged':True},indent=2));return
 release=ROOT/'build/release'/('opwolf-'+str(meta['build']));release.mkdir(parents=True,exist_ok=True)
 verify=args.source_tree/'verification';verify.mkdir(exist_ok=True)
 for name,data in reports.items():
  text=json.dumps(data,indent=2)+'\n';(verify/name).write_text(text)
  (release/'verification').mkdir(exist_ok=True);(release/'verification'/name).write_text(text)
 summary={'status':'passed','official_rom':meta,'uze_sha256':digest,'uze_bytes':len(uze),
  'validation_emulator_sha256':suite['emulator_sha256'],'constant_30_measured':True,'simulation_hz':30,'aim_and_cursor_hz':60,'source_build_byte_identical':True,
  'normal_combat_windows':12,'endurance_windows':12,'physical_mouse_windows':3,
  'combined_mouse_uzenet_cases':3,'combined_mouse_uzenet_fields_per_console':600,
  'combined_mouse_uzenet_exact_two_field_pictures':True,'p2_only_mouse_two_live_windows':True,
  'foreground_empty_wait_max_cycles':93,'foreground_poll_guard_cases':768,
  'network_qualification_provenance_included':proofs!={None},
  'free_running_all_mouse_uzenet_fields_minimum':300,
  'avr_original_quota_clears':12,'full_clear_resource_and_absolute_input_fixtures':True,
  'ambush_combat_windows':5,'ambush_variants':2,'confirmed_online_ambushes':True,
  'endurance_refills_are_test_fixtures':True,'hardware_tested':False,
  'program_bytes':build['flash_bytes'],'static_sram_bytes':build['static_sram_bytes'],
  'presentation':'SMS intro, six mission maps/briefings, surprise-attack warning, clear portraits, four endings, score tally, continue, statistics and Game Over',
  'pause_and_limited_continues':True,
  'full_health_on_mission_start':True,'independent_aim_speeds':6,'default_aim_speed_unchanged':True,
  'gunsight_setup':'LOCAL 1P/LOCAL 2P/UZENET chooser; independent local pad/mouse setup before play or pairing; no timeout',
  'title_menu':'Larger WOLF wordmark and framed native chooser; fixed input targets; idle until confirmation; online game-over returns local menus',
  'uart_receive_space_pause_cycles':72,'uart_receive_space_pause_only':True,
  'supplies_tables':'Independent player, clips and grenades rows; P2 table at right only in co-op; eight-pixel edge clearance on supplies screen',
  'results':'Short tally/statistics labels and numbers; numeric fields and presentation timing retained',
  'audio':build['audio']['synthesis'],'audio_cues':build['audio']['cue_count'],
  'enhanced_local_combat_windows':19,'enhanced_visible_cadence_cases':4,
  'coproc_bootstrap_baud':3579545,'coproc_pcm_baud':275350,'online_native_audio':True,
  'audio_muted_during_SD_presentation_loads':True,'quiet_frame_before_audio_resume':True,
  'native_enemy_atlases':21,'native_art_protected_piece_instances':450,
  'original_vehicle_and_guard_piece_instances':691,'connected_walking_and_hit_poses':12,
  'sensitivity_setup':'SPEED 1..6 with meters; Select or right mouse adjusts; Start/fire confirms',
  'destructible_scenery_sites':32,'scenery_cosmetic_only':True,'scenery_front_buffer_preserved':True,'scenery_geometry_cases':1024,'calculated_atlas_address_cases':3072,'scenery_shared_online_pixels_verified':True,
  'checks':list(reports)}
 (release/'verification.json').write_text(json.dumps(summary,indent=2)+'\n')
 (verify/'release.json').write_text(json.dumps(summary,indent=2)+'\n')
 for name in ('README.txt','official-rom.json','SPI-UZENET-AUDIT.md'):
  shutil.copy2(ROOT/name,release/name);shutil.copy2(ROOT/name,args.source_tree/name)
 shutil.copy2(ROOT/'default/OPWOLF.UZE',release/'OPWOLF.UZE')
 shutil.copy2(OUT/'emulator/combat.png',release/'gameplay.png')
 shutil.copy2(OUT/'ambush-avr/1-3/combat.png',release/'ambush.png')
 shutil.copy2(OUT/'mode-menu/pads/local-2p-setup.png',release/'options.png')
 shutil.copy2(OUT/'mode-menu/pads/title.png',release/'title.png')
 shutil.copy2(OUT/'presentation-check/statistics.png',release/'statistics.png')
 shutil.copy2(OUT/'presentation-check/supplies-safe-3.png',release/'supplies.png')
 shutil.copy2(OUT/'scenery-check/broken-window.png',release/'scenery.png')
 art_preview=args.preview_dir
 assert json.loads((art_preview/'verification.json').read_text())['uze_sha256']==digest
 shutil.copy2(art_preview/'enemy-preview.png',release/'enemies.png')
 from PIL import Image,ImageDraw
 names=('intro','briefing','post-0','ending-4');sheet=Image.new('RGB',(768,486))
 for i,name in enumerate(names):
  image=Image.open(OUT/'presentation-check'/(name+'.png')).convert('RGB')
  # Fixed capture viewport: 167 raster lines, five host pixels per line.
  image=image.crop((5,145,1413,980)).resize((384,228),Image.Resampling.NEAREST)
  sheet.paste(image,((i%2)*384,(i//2)*243+15))
  ImageDraw.Draw(sheet).text(((i%2)*384,(i//2)*243),name,fill='white')
 sheet.save(release/'presentation.png')
 (release/'index.html').write_text('''<!doctype html><html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Operation Wolf - UzeNet</title><style>body{max-width:900px;margin:3em auto;padding:0 1em;background:#10171d;color:#eee;font:17px/1.5 system-ui}a{color:#70d7e0}img{max-width:100%;height:auto}code{overflow-wrap:anywhere}</style>
<h1>Operation Wolf</h1><p>Uzebox &middot; v'''+meta['version']+''' &middot; Build '''+str(meta['build'])+'''</p>
<p>Six missions and both SMS surprise-attack variants with solo play, local co-op and Uzenet co-op. Either player can use a joypad or mouse, with separate health and ammunition.</p>
<p><a href="OPWOLF.UZE" download>Download OPWOLF.UZE</a> &middot; <a href="README.txt">Controls and release notes</a> &middot; <a href="source.tar.gz">Source and verification</a></p>
<p>Copy only <code>OPWOLF.UZE</code> to the SD card root and keep its filename. All runtime assets are embedded. The 128 KiB SPI RAM expansion is required.</p>
<p>30 fps is verified across the included AVR combat, endurance, ambush and mouse tests, with 60 Hz aiming, cursors and NES-derived audio through Contra&rsquo;s mixer. Select LOCAL 1P, LOCAL 2P or UZENET on the clean title, then set cursor speed for your local player(s). Select or right mouse adjusts; Start/fire confirms. Uzenet connects after local setup. LOCAL 1P stays single-player. Both players begin each mission at full life. Retry reloads normal sprite graphics while preserving original logical state. Controller settling uses required overlay clearing during latch-high; either port supports a joypad or mouse, including two mice. Physical Hyperkin and SPI receive/CS timing remain unqualified.</p>
<p>Optional enhanced sound for local play uses the coprocessor APU, with 2x synthesis and filtering. It falls back to Contra&rsquo;s mixer when unavailable; Uzenet keeps native sound. Initialization uses a 3.58 Mbps write-only burst, with a scanline-safe rate for continuous PCM. All 63 release checks pass, including enhanced sound across every mission, scene transitions, mouse workloads and exact two-field pictures.</p>
<p>Entered Uzenet endpoints can receive during scanout. The 72-cycle UART service pauses READY at the negotiated RX reserve; foreground code retains control of resumption and startup/baud holds. Unarmed and coprocessor paths retain their two-byte service. Sync edges and DAC positions are preserved.</p>
<p>v0.9.9 makes the supplies screen easier to read: each player has separate player, clips and grenades rows, with the P2 table at right only in co-op. Supplies-screen text stays clear of the outer eight logical pixels on both sides for NTSC overscan. Other screens have not been qualified for the same margin.</p>
<p>The port includes 32 breakable glass and wooden sections across five missions. Accepted gunfire and grenade requests create cosmetic damage shared by both players locally and over Uzenet. Damage persists while scrolling and resets on Retry or mission loading. Each framebuffer is updated during its own composition phase, preserving two-field pictures and complete sprite redraws. No static SRAM or separate runtime data files are added.</p>
<p>The larger WOLF title and framed mode chooser are retained, along with the corrected Jungle/Airport walkers, original reduced vehicle detail, narrower camp-guard head and compact results labels. Source palettes, 4&times;8 footprints, animation descriptors and game rules remain intact. Setup shows SPEED 1&ndash;6 with a meter; right mouse or Select adjusts it. Select also changes joypad sensitivity during play. Both online peers must update.</p>
<p>Includes six missions, both surprise attacks, original continue limits, score/statistics, rescue endings, replay difficulty and online cancellation/rejoin. Online game-over closes the Room before returning to the local chooser. X refills life or bypasses presentation; Y advances stages for testing. All twelve original-quota AVR clears use explicit resource and absolute-aim fixtures; solo commits also match executed SMS instructions. These are assisted checks, not an unassisted playthrough.</p>
<img src="presentation.png" alt="Original SMS intro, briefing, stage-clear portrait and ending running on the native port">
<img src="gameplay.png" alt="Operation Wolf co-op gameplay with resource icons">
<img src="ambush.png" alt="Both players fighting soldiers on the stationary SMS surprise-attack backdrop">
<img src="options.png" alt="Native gunsight setup showing independent player speed settings">
<img src="title.png" alt="Clean LOCAL 1P, LOCAL 2P and UZENET mode chooser">
<img src="supplies.png" alt="Independent P1 and P2 supplies tables inset from both screen edges; controlled resource values for validation">
<img src="statistics.png" alt="Compact statistics labels, counts, accuracy and score without explanatory paragraphs">
<img src="scenery.png" alt="Broken glass after a committed shot in a controlled native scenery fixture">
<img src="enemies.png" alt="Assembled native enemy sprite artwork; an art preview, not a gameplay recording">
<p>SHA-256: <code>'''+digest+'''</code></p><p><a href="verification.json">Verification summary</a> &middot; <a href="SPI-UZENET-AUDIT.md">SPI/UART audit</a> &middot; <a href="SHA256SUMS.txt">Checksums</a> &middot; <a href="https://github.com/weber21w/uzenet-main/tree/main/client-programs/OperationWolf">GitHub source</a> &middot; <a href="/roms.html">All downloads</a></p></html>''')
 with tarfile.open(release/'source.tar.gz','w:gz') as archive:
  for path in sorted(args.source_tree.rglob('*')):
   rel=path.relative_to(args.source_tree)
   if path.is_symlink() or any(x in ('build','__pycache__','.git') for x in rel.parts) or path.suffix.lower() in ('.sms','.nes','.pyc'):continue
   if path.is_file():archive.add(path,arcname=str(Path('OperationWolf')/rel),recursive=False)
 checksums=[]
 for path in sorted(release.rglob('*')):
  if path.is_file() and path.name!='SHA256SUMS.txt':checksums.append(hashlib.sha256(path.read_bytes()).hexdigest()+'  '+str(path.relative_to(release)))
 (release/'SHA256SUMS.txt').write_text('\n'.join(checksums)+'\n')
 print(json.dumps({'release_dir':str(release),'sha256':digest,'checks':len(reports)},indent=2))
if __name__=='__main__':main()
