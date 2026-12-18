"""Publish only the ROM covered by the current integrated regression reports."""
import hashlib
import json
import shutil
from pathlib import Path

root = Path(__file__).resolve().parents[1]
out = root / 'build/actors'
rom = out / 'MORTALK1.UZE'
sha = hashlib.sha256(rom.read_bytes()).hexdigest()
assert json.loads((out / 'build.json').read_text())['uze_sha256'] == sha
build=json.loads((out/'build.json').read_text())

# Queue timing is a required gate for any later user-requested release.
queue=json.loads((out/'damage-queues-checks.json').read_text())
assert queue['rom_sha256']==sha and queue['passed'] and queue['snapshot_bytes']==209 and len(queue['blocked_strike_cases'])==276
checks=['teleport','hitstop','world','single','select-reveal','challenger','three-mixer','audio-stream','loading','audio-menu','round','finish-transition','finishers','hidden-roster','boss-moves','pacing','close-special','dynamics','throw-roots','match-flow','punch-blood','throw-art','slide','slide-recovery','endurance','ring']
checks+=['reported-issues','casts','goro-soak','goro-web']
checks+=['air-kick-hold']
checks+=['combat-sound','rush-damage']
checks+=['audio-cues','recovery-audio','torpedo-drain']
checks+=['torpedo-pending','damage-queues']
checks+=['movement-helpers']
checks+=['sweeps']
if 'ClipBounds' in {line.split()[-1] for line in (out/'MK.sym').read_text().splitlines() if line.split()}:
    checks+=['clip-bounds']
if 'RowDamage' in {line.split()[-1] for line in (out/'MK.sym').read_text().splitlines() if line.split()}:
    checks+=['row-damage']
if json.loads((out/'assets.json').read_text()).get('sprite_storage')=='unified-packed':checks+=['native-sweep-pixels']
if build.get('network_enabled'):checks+=['network-cancel','rollback-state','rollback-game','network-socket-relay','network-socket-direct']
if build['intro_enabled']:checks+=['commercial-full','commercial-skip','commercial-pressure']
checks+=['recovery','recovery-render','fighter-loading','fatal-cache','retained-scroll','reptile','body-collision','versus','presentation-fixes','boss-results']
assets=json.loads((out/'assets.json').read_text())
if assets.get('native_torpedo_recoil'):checks+=['torpedo-recoil']
if assets.get('native_torpedo_miss'):checks+=['torpedo-miss']
if assets.get('native_torpedo_hit'):checks+=['torpedo-hit']
if assets.get('native_torpedo_hit_recoil'):checks+=['torpedo-hit-recoil']
if assets.get('native_torpedo_partial'):checks+=['torpedo-partial']
if assets.get('native_jump_recovery_records'):
    native=json.loads((out/'native-sweep-pixels-checks.json').read_text())
    assert native['native_diagonal_field_facings']==954
    assert native['native_uppercut_knee_field_facings']==2452 and native['native_sweep_field_facings']==796
    assert native['base_pose_facings']==386 and native['all_installed_pixels_equal_native_extraction']
    assert native['unaccounted_mk_bytes_unchanged'] and native['unrelated_resident_canvases_preserved']==(1041 if assets.get('native_torpedo_recoil') else 1058)
    if assets.get('native_torpedo_recoil'):assert native['retired_torpedo_snapshots']==17
for name in checks:
    path=out/f'{name}-checks.json'; report=json.loads(path.read_text())
    assert report['passed'] and path.stat().st_mtime>=rom.stat().st_mtime, name
    assert report['rom_sha256']==sha, name
loading=json.loads((out/'fighter-loading-checks.json').read_text())
assert len(loading['cases'])==12 and loading['all_selected_bytes_verified'] and loading['skipped_bytes_unchanged']
assert loading['fatal_cache_verified']
fatal_runtime=json.loads((out/'fatal-cache-checks.json').read_text())
assert fatal_runtime['shipped_bundles_reconstructed']==70 and fatal_runtime['throw_archive_verified']
assert fatal_runtime['runtime_archive_bytes']==build['fatality_asset_bytes']
teleport=json.loads((out/'teleport-checks.json').read_text())
assert teleport['physical_command_facings']==[0,1] and len(teleport['cases'])==6
assert len(teleport['inactive_landing_cases'])==8
sound=json.loads((out/'combat-sound-checks.json').read_text())
assert sound['native_block_trials']==42 and sound['consecutive_chip_checks']==112
assert sound['release_boundary_checks']==84 and len(sound['paired_throw_sounds'])==14
assert sound['spear_voice_and_impact'] and sound['replay_silent'] and sound['announcer_protected']
assert sound['stream_bytes_verified'] and sound['specials_interruptible']
rush=json.loads((out/'rush-damage-checks.json').read_text())
assert len(rush['hit_cases'])==48 and len(rush['block_cases'])==44 and len(rush['chip_ko_cases'])==44
assert len(rush['corrected_replays'])==44 and len(rush['finish_chip_ko_cases'])==44 and rush['duplicate_contact_checks']==352
assert (rush['asset_payload_unchanged'] or (assets.get('native_torpedo_recoil') and rush['graphics_change_accounted_for'])) and rush['snapshot_bytes']==209
if assets.get('native_torpedo_recoil'):
    torpedo=json.loads((out/'torpedo-recoil-checks.json').read_text())
    assert torpedo['corrected_field_replays']==352 and torpedo['source_display_facings']==116
    assert len(torpedo['integrated_block_cases'])==4 and len(torpedo['interruptions'])==20
    assert len(torpedo['complete_startup_blocks'])==12
    assert len(torpedo['wall_and_morph_cases'])==8 and len(torpedo['round_ending_chip_cases'])==4
    assert torpedo['walk_lookup_bytes_preserved']==576 and torpedo['no_extra_landing_sound']
    assert len(json.loads((out/'recovery-render-checks.json').read_text())['torpedo_framebuffer_cases'])==4
if assets.get('native_torpedo_miss'):
    miss=json.loads((out/'torpedo-miss-checks.json').read_text())
    assert miss['corrected_field_replays']==352 and miss['source_display_facings']==88
    assert len(miss['miss_cases'])==8 and len(miss['hit_carry_entry_cases'])==12 and len(miss['upright_facing_cases'])==8
    assert len(miss['contact_window_cases'])==96 and len(miss['wall_and_morph_cases'])==8
    assert miss['existing_canvases_preserved']==1722 and miss['walk_lookup_bytes_preserved']==576
    assert len(json.loads((out/'recovery-render-checks.json').read_text())['torpedo_miss_framebuffer_cases'])==8
if assets.get('native_torpedo_hit'):
    hit=json.loads((out/'torpedo-hit-checks.json').read_text());assert hit['passed'] and len(hit['avr_cases'])==56 and hit['native_motion_exact']
    assert hit['existing_pose_facings_preserved']==3462 and hit['existing_green_facings_preserved']==462 and hit['snapshot_bytes']==209
    assert len(json.loads((out/'recovery-render-checks.json').read_text())['torpedo_hit_framebuffer_cases'])==28
if assets.get('native_torpedo_hit_recoil'):
    recoil=json.loads((out/'torpedo-hit-recoil-checks.json').read_text());assert len(recoil['avr_cases'])==56 and recoil['native_field_facings']==1270 and recoil['corrected_field_replays']==2540
    assert recoil['existing_pose_facings_preserved']==3634 and recoil['existing_green_facings_preserved']==484 and recoil['snapshot_bytes']==209
cues=json.loads((out/'audio-cues-checks.json').read_text())
assert len(cues['jump_cases'])==42 and len(cues['effort_cases'])==56
assert len(cues['spi_descriptor_streams'])==60 and cues['native_waveform_verified_clips']==15 and cues['native_pcm_clips']==5
assert cues['music_track_boundaries']==256
assert len(sound['uppercut_voice_cases'])==48 and sound['interrupted_uppercut_silent'] and sound['announcer_id_cases']==256
assert len(sound['knee_reaction_sounds'])==56 and sound['boss_and_morph_knee_sounds']
sw=json.loads((out/'sweeps-checks.json').read_text())
assert len(sw['window_cases'])==336 and len(sw['fractional_damage_chains'])==224 and len(sw['proximity_cases'])==56 and len(sw['normal_damage_cases'])==56
assert len(sound['boss_cast_sounds'])==8 and len(sound['skull_impact_sounds'])==4 and sound['morphed_cast_sounds']
assert loading['combat_sound_cache_verified']
assert json.loads((out/'recovery-checks.json').read_text())['floor_impact_transitions']==21
assert json.loads((out/'recovery-checks.json').read_text())['uppercut_voice_transitions']==2
assert json.loads((out/'recovery-checks.json').read_text())['knee_voice_transitions']==7
assert json.loads((out/'recovery-checks.json').read_text())['sweep_impact_transitions']==7
assert json.loads((out/'recovery-checks.json').read_text())['walk_pose_fields']==868
if build.get('network_enabled'):
    state=json.loads((out/'rollback-state-checks.json').read_text())
    assert state['snapshot_slots']==8 and state['corrected_four_tick_windows']>=112 and state['crc_matches_zlib']
    assert state['ice_byte_patterns']==256
    assert state['corrected_knee_voice_replays']==list(range(7))
    assert state['corrected_sweep_contact_replays']==list(range(7))
    assert len(state['corrected_sweep_impact_replays'])==14
    assert state['corrected_uppercut_voice_replays']==[[3,0],[3,1],[5,0],[5,1]]
    network=json.loads((out/'rollback-game-checks.json').read_text())
    assert sum(network['repairs'])>0 and network['matched_steps']>=1280
    assert network['matched_steps']>=1200 and network['fatality_and_rematch'] and network['disconnect_returns_title']
    assert network['lost_reply_recovered'] and network['escaped_notification'] and network['slow_peer_fields']==90
    for route in ('relay','direct'):
        live=json.loads((out/f'network-socket-{route}-checks.json').read_text())
        assert sum(live['repairs'])>0 and live['matched_steps']>=1280
        assert live['matched_steps']>=1200 and live['fatality_and_rematch'] and live['disconnect_returns_title']
        assert live['lost_reply_recovered'] and live['escaped_notification'] and live['slow_peer_fields']==90
        counts=live['socket_counts']
        assert counts['tls_tickets']==2 and counts['relay_datagrams']>0 and counts['received_datagrams']>0
        if route=='direct':assert counts['direct_offers']==2 and counts['peer_datagrams']>0

throw_art=json.loads((out/'throw-art-checks.json').read_text())
assert throw_art['native_ring_framebuffer_checks']==6
hitstop=json.loads((out/'hitstop-checks.json').read_text())
assert len(hitstop['cases'])==120 and hitstop['high_kick_wait_ticks']==18
endurance=json.loads((out/'endurance-checks.json').read_text())
assert len(endurance['cases'])==21 and endurance['resident_throw_records']==4 and endurance['health_fraction_and_timer_carried'] and endurance['bonus_cache_isolation']
ring=json.loads((out/'ring-checks.json').read_text())
assert ring['facings']==[0,1] and ring['physical_command'] and ring['native_cast_art'] and ring['chip_ko']
assert ring['intervening_buttons_rejected'] and ring['expired_history_rejected']
boss_moves=json.loads((out/'boss-moves-checks.json').read_text())
assert len(boss_moves['native_projectile_speeds'])==4 and len(boss_moves['native_casts'])==8 and boss_moves['cast_framebuffer_pose_checks']==6
assert len(boss_moves['skull_contacts'])==24 and boss_moves['skull_flight_fields']==34 and boss_moves['morph_preserves_skull']
assert len(boss_moves['selected_bursts'])==3 and len(endurance['offscreen_entrances'])==2
assert endurance['hidden_wait_ticks']==40 and endurance['inward_entry_q4']==18
flow=json.loads((out/'match-flow-checks.json').read_text())
assert flow['shang_completion_waits_for_start'] and flow['defeat_overlay_pixels'] and flow['continue_without_loading']
assert flow['resident_retry_ladder_cases']==[1,7,11]
finish=json.loads((out/'finish-transition-checks.json').read_text())
assert finish['held_lethal_attack_preserves_finish'] and finish['full_finish_fields']==240 and finish['single_player_uppercuts'] and finish['block_held_handoff'] and finish['lethal_launch_completed'] and finish['full_finish_after_landing']
assert len(throw_art['cases'])==98 and throw_art['framebuffer_comparisons']==490 and throw_art['match_load_cache'] and throw_art['native_slide_framebuffer_checks']==6
native_slide=json.loads((out/'slide-recovery-checks.json').read_text())
assert native_slide['timelines']==28 and len(native_slide['avr_cases'])==112 and len(native_slide['integrated_contacts'])==56
assert native_slide['storage_idempotent'] and native_slide['tables_shared']
assert len(native_slide['boss_fallback_cases'])==8 and len(native_slide['lethal_contacts'])==28
assert native_slide['ordinary_contact_windows_unchanged'] and native_slide['lethal_terminal_holds'] and native_slide['world_motion_camera_independent']
slide=json.loads((out/'slide-checks.json').read_text())
assert slide['facings']==[0,1] and slide['native_command'] and slide['hit_recovery_after_contact']==39 and slide['blocked_recovery_after_contact']==18 and slide['chip_ko']
single=json.loads((out/'single-checks.json').read_text())
assert len(single['battle_plan_scroll_ticks'])==6
rounds=json.loads((out/'round-checks.json').read_text())
assert len(rounds['cases'])==14 and rounds['double_ko']
assert len(json.loads((out/'finish-transition-checks.json').read_text())['cases'])==14
close=json.loads((out/'close-special-checks.json').read_text())
assert len(close['late_entry_cases'])==56 and len(close['reach_cases'])==56
finishers=json.loads((out/'finishers-checks.json').read_text())
assert len(finishers['fatalities'])==14 and finishers['cpu_pit_fatality']
assert finishers['freeze_preserves_fatality_file'] and finishers['independent_actor_anchors']
assert finishers['resident_fatality_playback']
assert finishers['pit_native_spike_landings']==7 and len(finishers['player_pit_openings'])==14
assert all(r['ending_tick']==400 and 400-r['starting_tick']<=r['simulation_elapsed_fields']<=430-r['starting_tick'] and 400-r['starting_tick']<=r['elapsed_fields']+r['start_render_lag_fields'] and r['elapsed_fields']<=430-r['starting_tick'] for r in finishers['playback_gaps'])
hidden=json.loads((out/'hidden-roster-checks.json').read_text())
assert hidden['cases']==[7,8] and hidden['shang_morphs']==list(range(7)) and hidden['two_boss_match'] and hidden['stack_guard']
reptile=json.loads((out/'reptile-checks.json').read_text())
assert reptile['selection_routes']==36 and reptile['precolored_pose_facings']==2*len(json.loads((out/'reptile.json').read_text())['poses']) and len(reptile['recolor_cases'])==4
assert reptile['scorpion_source_unchanged'] and reptile['cpu_opponent']
if assets.get('reptile_inline_records'):assert [(r['facing'],r['mode']) for r in reptile['inline_recovery_facings']]==[(0,3),(1,3),(0,5),(1,5)]
commercial=json.loads((out/'commercial-full-checks.json').read_text()) if build['intro_enabled'] else None
world = json.loads((out / 'world-checks.json').read_text())
assert json.loads((out/'finishers-checks.json').read_text())['liu_native_uppercut_victims']==7
assert len(json.loads((out/'dynamics-checks.json').read_text())['jump_clearance'])==4
campaign=json.loads((out/'match-flow-checks.json').read_text())
assert campaign['campaign_arenas']==list(map(list,enumerate([0,3,4,2,5,1,0,3,4,1,1,1])))
assert campaign['continue_preserves_arena']
assert len(world['stages']) == 7 and len(world['reactions']) == 14 and len(world['cpu']) == 3
assert world['actor_dirty_history_and_overlap']
assert len(world['directional_jump_framebuffers'])==14
assert len(world['directional_kick_framebuffers'])==28 and world['raiden_full_body_casts']==[0,1]
retained=json.loads((out/'retained-scroll-checks.json').read_text())
assert len(retained['retained_effect_cases'])==49 and retained['framebuffer_comparisons']==147 and retained['both_buffer_histories']
rates = [stage['updates_per_second'] for stage in world['stages']]
if build.get('background_mode')=='sfa-single-plane':
    assert min(rates)>=30, ('drawing performance regression',rates)
    assert min(hidden['drawing_updates_per_second'].values())>=30
    assert reptile['drawing_updates_per_second']>=30
target = root / 'default/MORTALK1.UZE'
target.parent.mkdir(exist_ok=True)
shutil.copy2(rom, target)
assert hashlib.sha256(target.read_bytes()).hexdigest() == sha
report = dict(target=str(target), sha256=sha, bytes=target.stat().st_size,
              passed_checks=checks, stages=7, all_seven_fighters_resident=False,
              selective_fighter_loading=True,shang_loads_full_roster=True,
              fighter_loading_cases=loading['cases'],
              intro_enabled=build['intro_enabled'], battle_plan=True, battle_plan_resident=True,
              presentation_cache_bytes=54340+sum(x['bytes'] for x in json.loads((out/'assets.json').read_text())['directional_jump_extra']),liu_native_uppercut_victims=7,jump_clearance_cases=4,
              fatalities_preloaded=True,directional_jump_framebuffer_cases=14,
              unlock_code='Down, Up, Left, Left, A, Right, Down', hidden_fighters=['Goro','Shang Tsung'],reptile_opponent_only=True,
              hidden_drawing_updates_per_second=hidden['drawing_updates_per_second'],fatality_working_bytes=22528,
              cpu_difficulties=3, uzenet='SFA2 UART v4 four-field rollback' if build.get('network_enabled') else 'disabled',
              selection_texture_to_bottom=True, single_player_miniatures=1,
              p2_start_join=['selection','battle_plan','versus','combat','pause'], sequence_text='bright blood red',
              title_background='black', fatality_variants=56, finish_window_fields=240, persistent_ground_blood_spi_bytes=0,
              scrolling_drawing_updates_per_second=[min(rates), max(rates)],
              longest_scrolling_drawing_gap_ms=max(s['longest_gap_ms'] for s in world['stages']),
              locked_30fps=all(s['longest_gap_ms']<=1000/30 for s in world['stages']),
              framebuffer_bytes=build["framebuffer_bytes"],retained_framebuffer_width=256,retained_scroll_effect_cases=49,
              background_mode=build.get('background_mode','native-parallax'),direct_background_scanout=build.get('background_mode')=='sfa-single-plane',
              target_updates_per_second=30, target_reached=min(rates) >= 30,
              native_throw_victim_matchups=49,throw_framebuffer_checks=490,
              slide_recovery_fields={'miss':59,'hit':40,'block':19},
              slide_native_damage={'hit':10,'block':3},boss_idle_period_fields=[30,36],
              campaign_endurance_implemented=True,campaign_matches=12,
              campaign_arena_ids=[row[1] for row in campaign['campaign_arenas']],
              continue_preserves_arena=True,
              defeat_overlay=True,continue_reuses_match_assets=True,finish_attack_release_gate=True,
              ring_native_damage={'hit':19,'block':5},ring_cast_fields=58,ring_top=70,
              boss_projectile_velocity_q4=[72,63],boss_cast_fields=[60,108,149,190],shang_burst_counts=[2,3,4],high_kick_contact_wait_ticks=18,hitstop_regression_cases=120,endurance_native_spawn_roots=[-30,350],prebaked_animated_rows=9,boss_cast_releases=[[13],[26,67],[26,67,108],[26,67,108,149]],shang_skull_charge_fields=21,shang_skull_native_damage=24,shang_skull_flight_fields=34,skull_contact_cases=24,morph_preserves_skull=True,endurance_hidden_wait_ticks=40,endurance_player_round_cases=21,
              validation_note='Native emulator: independent framebuffer comparisons, moving fighters and camera, launch/sweep reactions, CPU, audio and rounds. Rates count completed drawing publications, not vsync.')
(out / 'published.json').write_text(json.dumps(report, indent=2))
print(json.dumps(report, indent=2))
