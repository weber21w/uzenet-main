"""Server-side build 19 publication; preflight by default, --publish to commit."""
from pathlib import Path
import hashlib,json,os,sqlite3,sys,zipfile
stage=Path(sys.argv[1]).resolve()
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
def read(name):return json.loads((stage/name).read_text())
m=read('manifest.json');blob=(stage/'BARBARIA.UZE').read_bytes();digest=hashlib.sha256(blob).hexdigest()
assert m['room_rom_id']=='BARBNET1' and m['build']==19
assert m['sha256']==digest and m['bytes']==len(blob) and b'BARBNET1' in blob
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,m['room_rom_id'],m['build'])
for name in ('summary','native','gameplay','audio','network','assembly','snapshots','assets','mixer','art'):
    proof=read(name+'.json');assert proof['passed'] and proof['rom_sha256']==digest,name
summary=read('summary.json');native=read('native.json');game=read('gameplay.json');net=read('network.json')
assert summary['flash_bytes']==61354 and summary['static_sram_bytes']==3621
assert summary['stack_watermark']==game['stack_watermark'] and game['stack_watermark']['untouched_margin']>=128
assert native['exact_frame_restored'] and native['background_and_blood_preserved']
assert native['release_gate'] and native['quit_to_modes'] and native['p2_pause_owner']
assert native['other_player_cannot_navigate'] and native['raster_misses']==0
assert len(game['avr_gameplay_cases'])>=113 and game['menus']['passed'] and game['menus']['retry']
assert game['consistent_motion']['passed'] and game['consistent_motion']['cases']==24
assert game['sid_music']['final_underruns']==0 and game['avr_audio']['sfx_underruns']==[0,0]
assert game['drag']['maximum_pixel_jump']<=1 and game['knockout_drag']['maximum_pixel_jump']<=1
assert game['blood']['late_pool'] and game['blood']['rewind_cleanup']
assert game['blood_effects']['head_drips'] and game['blood_effects']['bounce_splash']
assert game['blade_stains']['round_reset'] and game['blade_stains']['levels']==4
assert len(game['debug_decap'])==2 and all(c['head_pool'] and c['gnome'] for c in game['debug_decap'])
for name in ('boss_victory_sequence','boss_defeat_completed_sequence',
        'victory_menu_release_and_solo_restart','defeat_menu_release_and_versus_restart'):
    assert any(c['name']==name for c in game['avr_gameplay_cases']),name
assert net['pause_menu']['passed'] and all(net['pause_menu'].values())
assert net['simulation_steps']>=320 and net['music_underruns']==[0,0]
assert net['checksum_frames']==[[(64*(i+1))&255 for i in range(net['matched_settled_checks'])]]*2
assert net['states'][0]==net['states'][1] and len(set(net['states'][0]))==net['matched_settled_checks']
audio=read('audio.json');effects=audio['gameplay_effects']
assert effects['all_24'] and effects['both_lanes'] and len(effects['effects'])==24
assert all(c['exact_dac_match'] and c['neutral_tail'] for c in effects['effects'])
assert audio['resident_audio_bank']['passed'] and audio['resident_audio_bank']['bytes']==50609
at=61952+m['asset_bytes']['graphics']+m['asset_bytes']['sprites']
assert hashlib.sha256(blob[at:at+audio['resident_audio_bank']['bytes']]).hexdigest()==audio['resident_audio_bank']['expected_sha256']
assert read('frontend.json')['pause_back_quit'] and read('background-inputs.json')['backgrounds']==7
assert read('assets.json')['all_existing_assets_unchanged']
assert read('assembly.json')['pause_cases']==13312 and read('assembly.json')['crc_cases']==1024
assert read('assembly.json')['codec_states_cannot_enter_code_tails'] and read('assembly.json')['code_word_aligned']
snapshot=read('snapshots.json');assert snapshot['cases']==512 and snapshot['snapshot_bytes']==138
assert snapshot['display_byte_not_restored'] and snapshot['pause_edges_restored'] and snapshot['no_adjacent_writes']
mixer=read('mixer.json');assert mixer['cases']==864 and mixer['hsync_body_cycles']==240 and mixer['spi_accesses']==0
layout=read('layout.json');assert layout['reserved']==130928 and layout['free']==144
assert next(r['bytes'] for r in layout['regions'] if r['name']=='frontend')==487
regions=sorted(layout['regions'],key=lambda r:r['address'])
assert all(a['address']+a['bytes']<=b['address'] for a,b in zip(regions,regions[1:]))
assert regions[-1]['address']+regions[-1]['bytes']==131072
archive=(stage/m['source_file']).read_bytes();assert hashlib.sha256(archive).hexdigest()==m['source_sha256']
with zipfile.ZipFile(stage/m['source_file']) as z:
    assert z.testzip() is None
    for name,expected in summary['source_sha256'].items():
        assert hashlib.sha256(z.read('uzebox-master/demos/Barbarian/'+name)).hexdigest()==expected,name
    for name in ('platform/kernel/controllers.s','platform/pause.inc','tools/menu_texts.json','resources/gfx/bg-title.png'):
        assert z.getinfo('uzebox-master/demos/Barbarian/'+name).file_size>0,name
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id(m['room_rom_id'],include_unpublished=True)
if old and old['sha256']==digest and old['build']==m['build']:
    assert old['published'];print(json.dumps(dict(id=old['id'],published=True,unchanged=True,sha256=digest)));raise SystemExit(0)
assert old and old['id']==29 and old['build']==18 and old['published'],'Expected published build 18; nothing changed'
assert old['sha256']=='ceb603b0b611ad8caed5bf1c3b792258b9dc9333e70e668fdc7952124754b6d5'
assert all(r['build']<m['build'] for r in store.list_official_rom_releases(old['id']))
assert not store.find_official_rom_release_by_sha256(digest)
with store.connect() as db:
    actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
    assert actor,'Publishing account not found'
if '--publish' not in sys.argv:
    print(json.dumps(dict(ready=True,title=m['title'],build=m['build'],bytes=len(blob),sha256=digest)));raise SystemExit(0)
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
print(json.dumps(dict(id=result['id'],published=result['published'],build=result['build'],sha256=digest,
    download_url='/api/roms/'+str(result['id'])+'/download')))
