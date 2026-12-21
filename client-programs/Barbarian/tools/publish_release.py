"""Server-side catalog publication; preflight by default, --publish to commit.

Uses the site's validators, release-history transaction and audit method. Does
not change services, browser builds, account permissions or network settings.
"""
from pathlib import Path
import hashlib,json,os,sqlite3,sys,zipfile

stage=Path(sys.argv[1]).resolve()
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication

m=json.loads((stage/'manifest.json').read_text())
blob=(stage/'BARBARIA.UZE').read_bytes()
digest=hashlib.sha256(blob).hexdigest()
assert m['room_rom_id']=='BARBNET1' and m['build']==18
assert m['sha256']==digest and m['bytes']==len(blob)
assert b'BARBNET1' in blob
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,m['room_rom_id'],m['build'])
for name in ('startup.json','network.json','scaling.json'):
    proof=json.loads((stage/name).read_text());assert proof['passed'],name
    if 'rom_sha256' in proof:assert proof['rom_sha256']==digest,name
scaling=json.loads((stage/'scaling.json').read_text())
assert scaling['cases']==16416 and scaling['sprites']==76 and scaling['original_gameplay_coordinates']
assert scaling['four_actor_cases']==600
assert scaling['blade_cases']==2736 and scaling['foreground_cases']==600
details=json.loads((stage/'fighter-details.json').read_text())
assert details['passed'] and details['poses']==53 and details['pixels']==536
assert details['faces_unchanged'] and details['silhouettes_unchanged'] and details['muscle_pixels_never_metal']
foreground=json.loads((stage/'foreground.json').read_text())
assert foreground['bytes']==400 and len(foreground['scenes'])==5
walking=json.loads((stage/'walking.json').read_text())
assert walking['passed'] and walking['rom_sha256']==digest
assert walking['smoothed']['position_changes']>=24 and walking['smoothed']['maximum_pixel_jump']<=3
assert walking['matched_canonical_frames']>=30
assert walking['matched_canonical_states']
motion=json.loads((stage/'walk-unit.json').read_text())
assert all(motion[k] for k in ('immutable_gameplay','direction_reversals','facing_reset','reentry_reset','rewind_resets_group'))
assert json.loads((stage/'defaults.json').read_text())['cases']==256
controls=json.loads((stage/'controls.json').read_text())
assert controls['passed'] and controls['state_cases']==393216
assert json.loads((stage/'network.json').read_text())['simulation_steps']>=320
net=json.loads((stage/'network.json').read_text())
assert net['checksum_frames']==[[(64*(i+1))&255 for i in range(net['matched_settled_checks'])]]*2
assert net['states'][0]==net['states'][1] and len(set(net['states'][0]))==net['matched_settled_checks']
for name in ('network-summary.json','headroom.json'):
    proof=json.loads((stage/name).read_text());assert proof['passed'] and proof['rom_sha256']==digest,name
assert json.loads((stage/'sid-stream.json').read_text())['complete_loops']==[2,2,2]
graphics=json.loads((stage/'graphics.json').read_text())
assert graphics['passed'] and graphics['assets']==79 and graphics['standing_foot_row']==111
assert graphics['display']==[160,128]
assert graphics['seated_custom_woman'] and graphics['clean_stage_edges']==5
assert graphics['scaled_custom_balcony'] and graphics['custom_scene_pixels']==40960
backgrounds=json.loads((stage/'background-inputs.json').read_text())
assert backgrounds['passed'] and backgrounds['backgrounds']==7 and backgrounds['single_pixel_edits_preserved']
blitter=json.loads((stage/'blitter.json').read_text())
assert blitter['passed'] and blitter['rom_sha256']==digest and blitter['cases']==2000
startup=json.loads((stage/'startup.json').read_text())
assert startup['resident_audio_bank']['passed'] and startup['resident_audio_bank']['bytes']==50609
playback=json.loads((stage/'playback.json').read_text())
assert playback['passed'] and playback['rom_sha256']==digest
assert playback['resident_audio_bank']['passed']
assert playback['gameplay_effects']['all_24'] and playback['gameplay_effects']['both_lanes']
assert len(playback['gameplay_effects']['effects'])==24
assert all(c['exact_dac_match'] and c['neutral_tail'] for c in playback['gameplay_effects']['effects'])
motion=json.loads((stage/'motion.json').read_text())
assert motion['passed'] and motion['rom_sha256']==digest
assert motion['cadence']['maximum_idle_fields']<=5 and motion['cadence']['maximum_update_burst']<=5
assert abs(motion['cadence']['game_updates']-100)<=motion['cadence']['maximum_update_burst']
assert motion['blade_cadence']
assert startup['stack_watermark']['untouched_margin']>=128
assert startup['combat_performance']['deadline_misses']==0
assert any(c['name']=='head_gnome_B_6' for c in startup['avr_gameplay_cases'])
assert any(c['name']=='decap_spawns_gnome_B' for c in startup['avr_gameplay_cases'])
assert len(startup['avr_gameplay_cases'])>=113
assert startup['blade_stains']['passed'] and startup['blade_stains']['round_reset']
assert startup['blade_stains']['levels']==4 and startup['blade_stains']['players']==2
assert startup['blade_performance'] and 49.8<=startup['combat_performance']['game_hz']<=50.2
assert startup['blood_effects']['head_drips'] and startup['blood_effects']['bounce_splash']
assert startup['drag']['passed'] and startup['drag']['maximum_pixel_jump']<=1
assert startup['knockout_drag']['passed'] and startup['knockout_drag']['maximum_pixel_jump']<=1
assert startup['blood']['late_pool'] and startup['blood']['rewind_cleanup']
assert all(any(c['name']==f'enemy_palette_{i}' for c in startup['avr_gameplay_cases']) for i in range(8))
assert startup['sid_music']['final_underruns']==0
assert startup['menus']['passed'] and startup['menus']['retry'] and startup['menus']['online_cancel']
assert startup['consistent_motion']['passed'] and startup['consistent_motion']['cases']==24
filters=json.loads((stage/'sfx-filters.json').read_text())
assert filters['passed'] and filters['rom_sha256']==digest and filters['candidates']==432
selection=json.loads((stage/'sfx-selection.json').read_text())
assert selection['passed'] and selection['effects_bank_bytes']==50609 and selection['improved_clips']==24
assert selection['mastered_targets'] and selection['rate_lengths_unchanged'] and selection['unchanged_sources']
assert not selection['rate_lengths_gain_unchanged']
assert sum(c['selected']['name']=='unfiltered' for c in selection['results'])==11
assert filters['sha256']==selection['sha256']
sound_offset=61952+m['asset_bytes']['graphics']+m['asset_bytes']['sprites']
assert hashlib.sha256(blob[sound_offset:sound_offset+m['asset_bytes']['sound']]).hexdigest()==selection['sha256']
mastering=json.loads((stage/'sfx-mastering.json').read_text())
assert mastering['passed'] and mastering['rom_sha256']==digest and mastering['bank_sha256']==selection['sha256']
assert mastering['original_sources_unchanged'] and mastering['lengths_unchanged']
assert mastering['level_matched_preview_pairs']==24 and mastering['peak_bound']==96
assert all(c['decoded_ac_level_change_db']>.5 for c in mastering['decoded_levels'])
targets=json.loads((stage/'mastering-targets.json').read_text())
assert targets['original_sources_unchanged'] and targets['lengths_unchanged']
assert targets['max_gain_db']==12 and targets['soft_peak']==96 and len(targets['clips'])==24
assert json.loads((stage/'blood.json').read_text())['multirow_airborne_droplets']
assert json.loads((stage/'frontend.json').read_text())['passed']
layout=json.loads((stage/'layout.json').read_text())
assert layout['reserved']==130441 and layout['free']==631
assert next(r['bytes'] for r in layout['regions'] if r['name']=='music')==1024
regions=sorted(layout['regions'],key=lambda r:r['address'])
assert all(a['address']+a['bytes']<=b['address'] for a,b in zip(regions,regions[1:]))
assert regions[-1]['address']+regions[-1]['bytes']<=131072
mixer=json.loads((stage/'mixer.json').read_text())
assert mixer['passed'] and mixer['rom_sha256']==digest and mixer['cases']==864
for name in ('blood.json','enemy-colors.json','blades.json','head-football.json','head-flight.json'):
    assert json.loads((stage/name).read_text())['passed'],name
assert json.loads((stage/'blood.json').read_text())['neck_emitter']
assert json.loads((stage/'blood.json').read_text())['head_pool_cases']==22
assert json.loads((stage/'head-flight.json').read_text())['cases']==1721784
assert len(startup['debug_decap'])==2 and all(c['head_pool'] and c['gnome'] for c in startup['debug_decap'])
blade=json.loads((stage/'blades.json').read_text())
assert blade['attacker_only'] and blade['base_art_unchanged'] and blade['stages']==3 and blade['poses']==46
assert blade['steel_color']==7 and blade['decap_immediate_full']
assert net['blade_levels'][0]==net['blade_levels'][1]
assert json.loads((stage/'headroom.json').read_text())['gains']==[32,88,88]
for name in ('boss_victory_sequence','boss_defeat_completed_sequence',
             'victory_menu_release_and_solo_restart','defeat_menu_release_and_versus_restart'):
    assert any(c['name']==name for c in startup['avr_gameplay_cases']),name
ending=json.loads((stage/'ending-logic.json').read_text())
assert ending['passed'] and ending['hit_boundaries']==88320 and ending['round_transitions']==8
assert ending['victory'] and ending['completed_death'] and ending['menu_requests']
text=json.loads((stage/'ending-assets.json').read_text())
assert text['passed'] and text['bytes']==704
assert any(c['name']=='walking_reentry_reset' for c in startup['avr_gameplay_cases'])
assert json.loads((stage/'startup.json').read_text())['title']['start_enters_game']
audio=json.loads((stage/'startup.json').read_text())['avr_audio']
assert audio['sfx_underruns']==[0,0] and audio['non_neutral']>1000
scroll=json.loads((stage/'scrolling.json').read_text())
assert scroll['passed'] and scroll['rom_sha256']==digest
assert scroll['scrolling']['passed'] and scroll['scrolling']['world_blood_anchored']
assert scroll['scrolling']['death_camera_frozen'] and len(scroll['scrolling']['scenes'])==5
assert all(s['foreground_edges'] for s in scroll['scrolling']['scenes'])
assert scroll['life_bars']['passed'] and scroll['life_bars']['opaque'] and scroll['life_bars']['scanlines']==3
camera=json.loads((stage/'camera.json').read_text())
assert camera['passed'] and camera['rom_sha256']==digest
assert camera['scrolling_performance']['deadline_misses']==0
assert camera['scrolling_performance']['camera_changes']>=5
assert 49.3<=camera['scrolling_performance']['game_hz']<=50.7
woman=json.loads((stage/'woman-position.json').read_text())
assert woman['passed'] and woman['vertical_shift']==6 and woman['only_changed_scene']=='throne'
archive=(stage/m['source_file']).read_bytes()
assert hashlib.sha256(archive).hexdigest()==m['source_sha256']
rendering=json.loads((stage/'rendering.json').read_text())
assert rendering['rom_sha256']==digest and rendering['assets_unchanged']
assert rendering['flash_bytes']==61414 and rendering['static_sram_bytes']==3618
assert rendering['stack_watermark']==startup['stack_watermark']
assert not rendering['target_50hz_achieved']
for name in ('instructions.json','producer.json','hud.json','blood-foreground-asm.json'):
    proof=json.loads((stage/name).read_text())
    assert proof['passed'] and proof['rom_sha256']==digest,name
instructions=json.loads((stage/'instructions.json').read_text())
assert instructions['cases']==4800 and instructions['row_preparation_cases']==1800
producer=json.loads((stage/'producer.json').read_text())
assert producer['cases']==10624 and producer['consumer_interleavings']==384
assert all(producer[k] for k in ('exact_memory','exact_spi_bursts','exact_repeat_eof',
    'exact_music_handoff','abi_preserved','idle_without_stack','head_published_after_bytes'))
hud=json.loads((stage/'hud.json').read_text())
assert hud['cases']==114920 and hud['both_buffers_exact'] and hud['changed_player_bytes']==144
assert startup['life_bars']['slot_values']==[198,198,118,118]
assert startup['life_bars']['both_hud_buffers'] and startup['life_bars']['freed_rows_show_background']
blood=json.loads((stage/'blood.json').read_text())
assert blood['foreground_cases']==11880 and blood['foreground_occlusion']
assert blood['interior_foreground_reads']==0 and blood['foreground_byte_alignment']
blood_asm=json.loads((stage/'blood-foreground-asm.json').read_text())
assert blood_asm['cases']==1320 and blood_asm['contour_cases']==1792
assert blood_asm['actual_blood_and_contour_instructions'] and blood_asm['whole_spi_memory_exact']
assert scaling['blood_only_prepared_rows']==94 and scaling['high_head_above_24_preserved']
with zipfile.ZipFile(stage/m['source_file']) as z:
    assert z.testzip() is None
    for name,expected in rendering['source_sha256'].items():
        assert hashlib.sha256(z.read('uzebox-master/demos/Barbarian/'+name)).hexdigest()==expected,name
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id(m['room_rom_id'],include_unpublished=True)
if old and old['sha256']==digest and old['build']==m['build']:
    print(json.dumps(dict(id=old['id'],published=old['published'],unchanged=True,sha256=digest)))
    raise SystemExit(0)
assert old and old['id']==29 and old['build']==17 and old['published'],'Expected published build 17; nothing was changed'
assert old['sha256']=='c39466b6c9e23e125cec0b4c66a70225c7c41136ec13b37c769be698c1857727'
assert all(r['build']<m['build'] for r in store.list_official_rom_releases(old['id']))
assert not store.find_official_rom_release_by_sha256(digest)
with store.connect() as db:
    actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
    assert actor,'Publishing account not found'
if '--publish' not in sys.argv:
    print(json.dumps(dict(ready=True,title=m['title'],bytes=len(blob),sha256=digest)))
    raise SystemExit(0)

# Create the backup with restrictive permissions before SQLite writes to it.
backup=stage/'accounts-before.db'
with backup.open('xb'):pass
backup.chmod(0o600)
with sqlite3.connect(store.database_path) as src,sqlite3.connect(backup) as dst:src.backup(dst)
roms=Path('/var/lib/uzenet/roms');target=roms/('barbarian-'+digest+'.uze')
source_target=Path('/opt/uzenet/uzenet-site/try')/m['source_file']
source_created=False;rom_created=False
try:
    if source_target.exists():assert hashlib.sha256(source_target.read_bytes()).hexdigest()==m['source_sha256']
    else:
        with source_target.open('xb') as f:f.write(archive)
        source_target.chmod(0o644);source_created=True
    with target.open('xb') as f:f.write(blob)
    rom_created=True;target.chmod(0o640)
    owner=roms.stat();os.chown(target,owner.st_uid,owner.st_gid)
    result=store.update_official_rom(actor[0],old['id'],m['room_rom_id'],m['build'],m['title'],m['version'],
        m['description'],m['release_notes'],'BARBARIA.UZE',target.name,len(blob),digest,'local-deploy')
except BaseException:
    if rom_created:target.unlink()
    if source_created:source_target.unlink()
    raise
(stage/'published.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps(dict(id=result['id'],published=result['published'],sha256=digest,
    download_url='/api/roms/'+str(result['id'])+'/download')))
