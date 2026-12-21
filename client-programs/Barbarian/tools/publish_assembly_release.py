"""Server-side immutable build 20: read-only preflight, --publish commits."""
from pathlib import Path
import hashlib,json,os,sqlite3,sys,zipfile
stage=Path(sys.argv[1]).resolve()
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
def read(name):return json.loads((stage/name).read_text())
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
m=read('manifest.json');blob=(stage/'BARBARIN.UZE').read_bytes();digest=hashlib.sha256(blob).hexdigest()
assert (m['room_rom_id'],m['build'])==('BARBNET1',20)
assert m['sha256']==digest and m['bytes']==len(blob) and b'BARBNET1' in blob
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,m['room_rom_id'],m['build'])
rename=read('rom-target.json')
assert rename['passed'] and rename['target']=='BARBARIN.UZE' and rename['rom_sha256']==digest
assert rename['code_layout_unchanged'] and rename['assets_unchanged']
for name,h in m['proof_sha256'].items():assert sha(stage/name)==h,name
s=read('summary.json')
assert s['passed'] and s['adopted'] and s['rom_sha256']==digest
assert (s['flash'],s['static_sram'],s['spi_reserved'],s['spi_free'])==(61372,3601,130928,144)
assert m['assets_unchanged_since_build19']
for name in ('model','native','pause','network','scanout'):
 p=read(name+'.json');assert p['passed'] and p['rom_sha256']==digest,name
model=read('model.json');assert (model['cases'],model['irq_cases'])==(1800,780)
for key in ('exact_memory','exact_spi_stream','abi_preserved','no_raster_collisions','no_early_read_write_or_deselect'):
 assert model[key],key
n=read('native.json');assert len(n['avr_gameplay_cases'])==113
assert all(n[k]['passed'] for k in ('menus','scrolling','life_bars','consistent_motion','drag'))
assert n['stack_watermark']['untouched_margin']>=128
assert n['sid_music']['final_underruns']==0 and n['avr_audio']['sfx_underruns']==[0,0]
fx=n['gameplay_effects'];assert fx['passed'] and len(fx['effects'])==24
assert all(e['exact_dac_match'] and e['neutral_tail'] for e in fx['effects'])
for name in ('boss_victory_sequence','boss_defeat_completed_sequence',
 'victory_menu_release_and_solo_restart','defeat_menu_release_and_versus_restart'):
 assert any(c['name']==name for c in n['avr_gameplay_cases']),name
pause=read('pause.json')
assert pause['exact_frame_restored'] and pause['background_and_blood_preserved'] and not pause['raster_misses']
net=read('network.json');assert net['pause_menu']['passed'] and all(net['pause_menu'].values())
assert net['simulation_steps']>=320 and net['matched_settled_checks']==5 and net['music_underruns']==[0,0]
assert net['states'][0]==net['states'][1] and len(set(net['states'][0]))==5
assert all(v['untouched_margin']>=128 for v in net['stack_watermark'])
scan=read('scanout.json');assert scan['cases']==56 and scan['exact_spi_and_dac_cycles']
audio=read('audio.json');assert audio['rom_sha256']==digest and audio['loop_sfx']
a=audio['tests'][0];assert len(a['evaluations'])==12 and a['maximum_audio_service_gap_ms']<12
assert a['audio_underruns']==dict(music=0,effects=[0,0])
trace=read('after.json');assert trace['rom_sha256']==digest
assert {t['mode'] for t in trace['tests']}=={'moving','wound','camera-live','poses'}
assert all(len(t['evaluations'])==48 for t in trace['tests'])
layout=read('layout.json');assert (layout['reserved'],layout['free'])==(130928,144)
archive=stage/m['source_file'];assert sha(archive)==m['source_sha256']
with zipfile.ZipFile(archive) as z:
 assert z.testzip() is None
 for name,h in m['source_files_sha256'].items():
  assert hashlib.sha256(z.read(name)).hexdigest()==h,name
 for name,h in s['source_sha256'].items():
  assert hashlib.sha256(z.read('uzebox-master/demos/Barbarian/'+name)).hexdigest()==h,name
 for name in ('platform/presentation.s','platform/compose_frame.s','platform/sid_refill.s',
  'platform/graphics_bus.s','platform/kernel/controllers.s','platform/pause.inc','resources/gfx/bg-title.png'):
  assert z.getinfo('uzebox-master/demos/Barbarian/'+name).file_size>0,name
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id(m['room_rom_id'],include_unpublished=True)
if old and old['sha256']==digest and old['build']==m['build']:
 assert old['published'];print(json.dumps(dict(id=old['id'],build=20,published=True,unchanged=True,sha256=digest)));raise SystemExit(0)
assert old and old['id']==29 and old['published']
assert (old['build'],old['sha256'])==(m['expected_previous_build'],m['expected_previous_sha256']),'Catalog changed; no mutation performed'
assert all(r['build']<m['build'] for r in store.list_official_rom_releases(old['id']))
assert not store.find_official_rom_release_by_sha256(digest)
assert hashlib.sha256((Path('/var/lib/uzenet/roms')/old['stored_name']).read_bytes()[61952:]).digest()==hashlib.sha256(blob[61952:]).digest()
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
 if source_target.exists():assert sha(source_target)==m['source_sha256']
 else:
  with source_target.open('xb') as f:f.write(archive.read_bytes())
  source_target.chmod(0o644);source_created=True
 with target.open('xb') as f:f.write(blob)
 rom_created=True;target.chmod(0o640)
 owner=roms.stat();os.chown(target,owner.st_uid,owner.st_gid)
 result=store.update_official_rom(actor[0],old['id'],m['room_rom_id'],m['build'],m['title'],m['version'],
  m['description'],m['release_notes'],'BARBARIN.UZE',target.name,len(blob),digest,'local-deploy')
except BaseException:
 # Keep payloads if the catalog transaction committed before a later error.
 selected=store.get_official_rom_by_room_id(m['room_rom_id'],include_unpublished=True)
 if not selected or selected['sha256']!=digest:
  if rom_created:target.unlink()
  if source_created:source_target.unlink()
 raise
(stage/'published.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps(dict(id=result['id'],published=result['published'],build=result['build'],sha256=digest,
 download_url='/api/roms/'+str(result['id'])+'/download')))
