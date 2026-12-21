"""Server-side immutable build 21: validate first; --publish commits."""
from pathlib import Path
import hashlib,json,os,sqlite3,sys,zipfile
stage=Path(sys.argv[1]).resolve()
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
def read(name):return json.loads((stage/name).read_text())
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
m=read('manifest.json');blob=(stage/'BARBARIN.UZE').read_bytes();digest=hashlib.sha256(blob).hexdigest()
assert (m['room_rom_id'],m['build'])==('BARBNET1',21)
assert m['sha256']==digest and m['bytes']==len(blob) and b'BARBNET1' in blob
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,m['room_rom_id'],m['build'])
for name,h in m['proof_sha256'].items():assert sha(stage/name)==h,name
s=read('summary.json');prior=read('baseline-summary.json');native=read('native.json')
assert s['passed'] and s['rom_sha256']==digest and s['idle_ticks']==1500
assert prior['passed'] and s['baseline_rom_sha256']==prior['rom_sha256']==m['baseline_sha256']
assert (s['flash_bytes'],s['static_sram_bytes'])==(61432,3603)
layout=read('layout.json');assert (layout['reserved'],layout['free'])==(130986,86)
assert native['passed'] and native['rom_sha256']==digest and native['idle_ticks']==1500
assert 29.9<native['idle_seconds']<30.1 and len(native['demo_exit_cases'])==20
for key in ('title_activity_resets_wait','original_demo_ai','natural_demo_return_to_title',
            'controls_never_attract','real_game_starts_with_demo_off','pause_never_attract'):
    assert native[key],key
assert native['music_underruns']==0 and native['effects_underruns']==[0,0] and native['raster_misses']==0
assert prior['fatal_hit_cases']==4096 and prior['fatal_hud_cases']==24 and prior['native_gameplay_cases']==86
assert prior['native_stack']['untouched_margin']>=128
assert all(v['untouched_margin']>=128 for v in prior['online_stack'])
for key,value in prior['evidence'].items():
    assert sha(stage/('baseline-'+key+'.json'))==value['sha256'],key
baseline=(stage/'validation-baseline.UZE').read_bytes()
assert hashlib.sha256(baseline).hexdigest()==m['baseline_sha256']
assert len(baseline)==len(blob) and baseline[61952:]==blob[61952:]
changed=[i for i,(a,b) in enumerate(zip(baseline[512:61952],blob[512:61952])) if a!=b]
assert changed==s['program_changed_byte_offsets'] and len(changed)==8
assert sha(stage/'validation-baseline.c')==m['baseline_source_sha256']
archive=stage/m['source_file'];assert sha(archive)==m['source_sha256']
with zipfile.ZipFile(archive) as z:
    assert z.testzip() is None
    for name,h in m['source_files_sha256'].items():assert hashlib.sha256(z.read(name)).hexdigest()==h,name
    for name,h in m['png_sha256'].items():
        assert hashlib.sha256(z.read('uzebox-master/demos/Barbarian/'+name)).hexdigest()==h,name
    assert len(m['png_sha256'])==107
    source=(stage/'validation-baseline.c').read_text().replace(
        '/* Original GOTOU 100: title delay. START still skips during this port stage. */',
        '/* GOTOU 100: 30 seconds idle at the 50 Hz simulation rate. */').replace(
        'g->temps >= 200 || g->arret','g->temps >= 1500 || g->arret')
    assert z.read('uzebox-master/demos/Barbarian/Barbarian.c').decode().replace('\r\n','\n')==source
    assets=b''.join(z.read('uzebox-master/demos/Barbarian/data/'+n)
                    for n in ('BARB-GFX.DAT','BARB-SPR.DAT','BARB-SND.DAT','BARB-SID.DAT'))
    assert assets==blob[61952:]
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id(m['room_rom_id'],include_unpublished=True)
if old and old['sha256']==digest and old['build']==m['build']:
    assert old['published'];print(json.dumps(dict(id=old['id'],build=21,published=True,unchanged=True,sha256=digest)));raise SystemExit(0)
assert old and old['id']==29 and old['published']
assert (old['build'],old['sha256'])==(m['expected_previous_build'],m['expected_previous_sha256']),'Catalog changed; no mutation performed'
assert all(v['build']<21 for v in store.list_official_rom_releases(old['id']))
assert not store.find_official_rom_release_by_sha256(digest)
assert sha(Path('/var/lib/uzenet/roms')/old['stored_name'])==m['expected_previous_sha256']
with store.connect() as db:
    actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
    assert actor,'Publishing account not found'
if '--publish' not in sys.argv:
    print(json.dumps(dict(ready=True,id=29,title=m['title'],build=21,bytes=len(blob),sha256=digest)));raise SystemExit(0)
backup=stage/'accounts-before.db'
with backup.open('xb'):pass
backup.chmod(0o600)
with sqlite3.connect(store.database_path) as src,sqlite3.connect(backup) as dst:src.backup(dst)
roms=Path('/var/lib/uzenet/roms');target=roms/('barbarian-'+digest+'.uze')
source_target=Path('/opt/uzenet/uzenet-site/try')/m['source_file']
source_created=False;rom_created=False
try:
    if source_target.exists():assert sha(source_target)==m['source_sha256']
    else:
        with source_target.open('xb') as f:f.write(archive.read_bytes())
        source_target.chmod(0o644);source_created=True
    with target.open('xb') as f:f.write(blob)
    rom_created=True;target.chmod(0o640)
    owner=roms.stat();os.chown(target,owner.st_uid,owner.st_gid)
    result=store.update_official_rom(actor[0],old['id'],m['room_rom_id'],21,m['title'],m['version'],
        m['description'],m['release_notes'],'BARBARIN.UZE',target.name,len(blob),digest,'local-deploy')
except BaseException:
    selected=store.get_official_rom_by_room_id(m['room_rom_id'],include_unpublished=True)
    if not selected or selected['sha256']!=digest:
        if rom_created:target.unlink()
        if source_created:source_target.unlink()
    raise
(stage/'published.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps(dict(id=result['id'],published=result['published'],build=result['build'],sha256=digest,
    download_url='/api/roms/'+str(result['id'])+'/download')))
