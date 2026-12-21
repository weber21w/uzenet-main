"""Run on uzenet.us to publish the staged, byte-verified Gauntlet release.

Uses the catalog's existing AccountStore transaction/audit API. No services,
web emulator code, accounts, or other game entries are changed.
"""
from pathlib import Path
import hashlib,json,os,shutil,sqlite3,struct,sys,zlib

release=Path(__file__).resolve().parent
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication

manifest=json.loads((release/'manifest.json').read_text())
blob=(release/'GAUNT128.UZE').read_bytes()
digest=hashlib.sha256(blob).hexdigest()
assert digest==manifest['sha256'] and len(blob)==manifest['file_size']
assert manifest['room_rom_id']=='GAUNTLET' and manifest['build']>=2
assert struct.unpack_from('<I',blob,8)[0]==manifest['flash']<=61440
assert zlib.crc32(blob[512:512+manifest['flash']])==struct.unpack_from('<I',blob,334)[0]
UzeNetApplication._validate_uze_blob(blob)
identity=UzeNetApplication._validate_uzenet_release_identity(blob,'GAUNTLET',manifest['build'])
assert blob[61952:61956]==b'GAF2' and blob[409]==2
for field,limit,required in (('title',80,True),('version',32,False),('description',240,False),('release_notes',1000,False)):
    assert UzeNetApplication._validate_rom_text(manifest[field],field,limit,required)==manifest[field]
UzeNetApplication._validate_rom_file_name('GAUNT128.UZE')
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id('GAUNTLET',include_unpublished=True)
assert old and old['id']==manifest['previous']['id'] and old['published'],'Existing published Gauntlet entry required'
proof=json.loads((release/'verification.json').read_text())
assert proof['passed'] and proof['binary_sha256']==digest
if proof.get('kind')=='three-slot-saves':
    saves=proof['saves'];room=proof['network']
    assert saves['passed'] and saves['slots']==3 and saves['real_bl5_writes']
    assert saves['process_restart'] and saves['local_coop_profiles']
    assert saves['only_save_extent_changed'] and saves['save_stack_guard']>=32
    assert proof['storage_avr']['passed'] and proof['storage_avr']['checks']==12103
    assert room['passed'] and room['rom_sha256']==digest and room['matched_updates']>=100
    assert all(s['state']==3 and s['error']==0 for s in room['last_states'])
    assert proof['raster']['passed'] and proof['raster']['protected_bytes']==16166
    assert proof['memory']['flash']==manifest['flash'] and proof['memory']['sram']==manifest['sram']
    assert proof['assets']['assets']==manifest['bundled_assets'] and proof['assets']['bytes']==len(blob)
    assert proof['blank_published_slots'] and proof['normal_progression']
    assert proof['migration']['passed'] and proof['test_preset']['passed']
elif proof.get('kind')=='online-menu-feedback':
    failure=proof['failure'];navigation=proof['navigation'];game=proof['gameplay']
    for result in (failure,navigation,game):
        assert result['passed'] and result['binary_sha256']==digest
    assert failure['real_bootstrap_timeout'] and failure['visible_error']
    assert failure['no_silent_solo'] and failure['start_returns_to_title']
    assert failure['stack_guard']>=32
    assert navigation['online_selected'] and navigation['B_starts_new_game']
    assert len(navigation['moves'])==12
    for move in navigation['moves']:
        assert move['blank_fields']==move['panel_loads']==move['save_reads']==0
        assert move['fields']<=1
    saves=proof['saves']
    assert saves['passed'] and saves['slots']==3 and saves['real_bl5_writes']
    assert saves['process_restart'] and saves['local_coop_profiles']
    assert saves['only_save_extent_changed'] and saves['save_stack_guard']>=32
    endpoint=proof['endpoint']
    assert endpoint['passed'] and len(endpoint['output'])==8
    assert all('PASS:' in line for line in endpoint['output'])
    assert proof['browser_status']['passed'] and proof['browser_status']['checks']>=20
    assert proof['browser_status']['script_sha256']==hashlib.sha256((release/'uzenet-merged-20261214.js').read_bytes()).hexdigest()
    assert game['updates']>=120 and game['gameplay_states_equal']
    assert game['complete_spi_snapshots_equal'] and game['spi_snapshots']>=3
    assert proof['raster']['passed'] and proof['raster']['protected_bytes']==16166
    assert proof['unchanged_payloads_except_pause'] and proof['blank_published_slots']
    assert proof['assets']['assets']==manifest['bundled_assets'] and proof['assets']['bytes']==len(blob)
    assert proof['memory']['flash']==manifest['flash'] and proof['memory']['sram']==manifest['sram']
    assert not proof['public_multiplayer_certified'] and not proof['gameplay_limits_or_rules_changed']
elif proof.get('kind')=='online-checkpoint-startup':
    package=proof['packaging'];uart=proof['uart_entry']
    assert package['single_padded_uze'] and package['packrom_dependency']
    assert package['assets']==manifest['bundled_assets']==11 and package['bytes']==len(blob)
    assert package['payloads_unchanged'] and package['blank_slots']
    save_record=next(61952+i*32 for i in range(1,12)
        if blob[61952+i*32:61952+i*32+13].split(b'\0')[0]==b'SAVES.DAT')
    save_size,save_sector=struct.unpack_from('<II',blob,save_record+16)
    assert save_size==3072 and blob[save_sector*512:save_sector*512+save_size]==b'\xff'*3072
    assert uart['passed'] and uart['flag_phase_capacity_cases']==65536 and uart['beacon_timings']==35
    assert uart['old_missed_entries']>0 and uart['new_missed_entries']==0
    assert uart['processor_flags_preserved'] and uart['actual_module_detector']
    assert len(proof['paired_startups'])>=4
    for pair in proof['paired_startups']:
        assert pair['passed'] and pair['rom_sha256']==digest and pair['matched_updates']>=8
        assert not pair['public_server'] and not pair['hardware']
        assert pair['checkpoint']['waiting_world_frozen'] and pair['host_updates_before_join']==0
        assert sorted(pair['checkpoint']['profile_seats'])==[0,1]
        assert len(pair['main_frame_pointers'])==2 and len(set(pair['main_frame_pointers']))==1
        assert len(pair['last_states'])==2
        assert all(s['state']==3 and s['error']==0 for s in pair['last_states'])
    game=proof['offline'];failure=proof['visible_network_failure'];checkpoint=proof['shared_checkpoint']
    for result in (game,failure,checkpoint):
        assert result['passed'] and result['binary_sha256']==digest
    assert game['updates']>=120 and game['gameplay_states_equal']
    assert game['complete_spi_snapshots_equal'] and game['spi_snapshots']>=3
    assert failure['real_bootstrap_timeout'] and failure['visible_error']
    assert failure['no_silent_solo'] and failure['start_returns_to_title'] and failure['stack_guard']>=32
    for key in ('real_host_save','guest_menu_blocked','both_profiles_restored',
        'waiting_does_not_advance_world','waiting_banner_pixels_verified','start_cancels_wait',
        'host_snapshot_preserves_partner','client_snapshot_restores_checkpoint_marker',
        'guest_choice_does_not_reset_saved_hero','barrier_releases_confirmed_update','only_save_extent_changed'):
        assert checkpoint[key],key
    assert proof['endpoint_modes']==12 and proof['avr_policy_cases']==8192
    assert proof['avr_request_cases']==69632 and proof['avr_bootstrap_cases']==8192
    assert proof['protected_raster_bytes']==16166 and proof['c_reference_syntax_passed']
    assert proof['memory']['flash']==manifest['flash'] and proof['memory']['sram']==manifest['sram']
    assert not proof['public_browser_tested'] and not proof['hardware_tested'] and proof['limitations']
elif proof.get('kind')=='normal128k-optimization':
    verified=proof['preservation']
    assert verified['passed'] and verified['binary_sha256']==digest
    assert verified['all_asset_payloads_unchanged']
    for level,updates in (('91',320),('100',320),('9',720)):
        replay=verified['replays'][level]
        assert replay['state_and_spi_trace_equal'] and replay['updates']==updates
        assert replay['candidate']['black_frames']==0
        if level=='9':assert replay['candidate']['partial_frames']==0
    for name,cases in (('movement',38080),('contact',4096),('collision-cull',15360)):
        assert proof['units'][name]['passed'] and proof['units'][name]['cases']==cases
    for result in proof['native'].values():
        assert result['passed'] and result['binary_sha256']==digest and result['cases']>0
    for result in proof['sprites'].values():
        assert result['passed'] and result['binary_sha256']==digest and result['cases']==16
    assert proof['raster']['passed'] and proof['raster']['protected_bytes']==16166
    assert proof['tas_source']['passed']
    assert proof['c_runtime']['project_c_translation_units']==0
    assert proof['memory']['flash']==manifest['flash'] and proof['memory']['sram']==manifest['sram']
    assert verified['assets']['assets']==manifest['bundled_assets'] and verified['assets']['bytes']==len(blob)
    assert proof['blank_published_slots'] and manifest['bundled_saves']
    assert not proof['gameplay_limits_or_rules_changed']
elif 'fixtures' in proof:
    for mode in ('cardinal','diagonal'):
        fixture=proof['fixtures'][mode]
        assert fixture['states_and_spi_identical'] and fixture['after']['updates']==720
        assert fixture['after']['missed_frames']==fixture['after']['partial_frames']==fixture['after']['black_frames']==0
else:
    # Later assembly passes use focused oracles and a bounded gameplay run.
    # Release notes state this scope; do not claim the older 720-update proof
    # applies to new bytes.
    fixture=proof['fixture']
    assert fixture['level']==9 and fixture['players']==2 and fixture['updates']>=120
    assert fixture['states_equal'] and fixture['shared_full_spi_snapshots']>=3
    assert fixture['after']['missed_frames']==fixture['after']['partial_frames']==fixture['after']['black_frames']==0
    assert proof['unit']['passed'] and proof['unit']['cases']>0
    assert proof['emulator']['passed'] and proof['emulator']['binary_sha256']==digest
    assert proof['emulator']['cases']>0 and proof['tas_sections']
    assert proof['memory']['flash']==manifest['flash'] and proof['memory']['sram']==manifest['sram']
    assert proof['assets']['assets']==manifest['bundled_assets'] and proof['assets']['bytes']==len(blob)
    assert not proof['gameplay_limits_or_rules_changed']
if old['sha256']==digest and old['build']==manifest['build']:
    result=old
else:
    assert old['sha256']==manifest['previous']['sha256'] and old['build']==manifest['previous']['build'],'Catalog changed; inspect before replacing'
    retained=store.list_official_rom_releases(old['id'])
    assert manifest['build']>max([old['build']]+[r['build'] for r in retained])
    assert not store.find_official_rom_release_by_sha256(digest),'Duplicate release bytes already retained'
    with store.connect() as db:
        actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
        assert actor
    if '--check' in sys.argv:
        print(json.dumps({'validated':True,'sha256':digest,'file_size':len(blob),'embedded_identity':identity,'catalog_id':old['id'],'previous_build':old['build'],'new_build':manifest['build']}))
        raise SystemExit(0)
    os.umask(0o077)
    backup=release/'accounts-before.db'
    assert not backup.exists()
    with sqlite3.connect(store.database_path) as source,sqlite3.connect(backup) as target:
        source.backup(target)
    backup.chmod(0o600)
    roms=Path('/var/lib/uzenet/roms')
    target=roms/('gauntlet-'+digest+'.uze')
    public=Path('/opt/uzenet/uzenet-site/downloads')/('gauntlet-development-build'+str(manifest['build']))
    if target.exists():assert hashlib.sha256(target.read_bytes()).hexdigest()==digest
    else:
        with target.open('xb') as output:output.write(blob)
    target.chmod(0o640);owner=roms.stat();os.chown(target,owner.st_uid,owner.st_gid)
    stage=public.with_name('.'+public.name+'-staging')
    assert not stage.exists();stage.mkdir(mode=0o755);stage.chmod(0o755)
    public_files=['GAUNT128.UZE','manifest.json','release-notes.txt']
    if proof.get('kind')=='three-slot-saves' or manifest.get('bundled_saves'):public_files+=['save_slots.py','SAVES.md']
    for name in public_files:
        shutil.copy2(release/name,stage/name);(stage/name).chmod(0o644)
    assert hashlib.sha256((stage/'GAUNT128.UZE').read_bytes()).hexdigest()==digest
    os.replace(stage,public)
    result=store.update_official_rom(actor[0],old['id'],'GAUNTLET',manifest['build'],manifest['title'],manifest['version'],
        manifest['description'],manifest['release_notes'],'GAUNT128.UZE',target.name,len(blob),digest,'local-deploy')
    assert any(r['sha256']==manifest['previous']['sha256'] for r in store.list_official_rom_releases(old['id'])),'Previous release was not retained'

report={key:result[key] for key in ('id','room_rom_id','build','version','sha256','published')}
report['download_url']=f'https://uzenet.us/api/roms/{result["id"]}/download'
report['static_url']='https://uzenet.us/downloads/gauntlet-development-build'+str(manifest['build'])+'/GAUNT128.UZE'
report['browser_url']='https://uzenet.us/try/'
(release/'publication.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report))
