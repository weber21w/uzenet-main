"""Run on uzenet.us: inspect, preflight, or publish a retained catalog release.

The existing AccountStore transaction retains release history and audits the
update. Old ROM files remain available; a database backup precedes mutation.
"""
from pathlib import Path
import argparse,hashlib,json,os,sqlite3,sys

p=argparse.ArgumentParser(description=__doc__)
p.add_argument('stage',type=Path,nargs='?');p.add_argument('--inspect',action='store_true')
p.add_argument('--publish',action='store_true');a=p.parse_args()
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id('MEGALEM1',include_unpublished=True)
assert old and old['id']==30 and old['published'],'Expected existing official MegaLemmings entry'
releases=store.list_official_rom_releases(old['id'])
roms=Path('/var/lib/uzenet/roms')
old_path=roms/old['stored_name']
assert old_path.is_file() and hashlib.sha256(old_path.read_bytes()).hexdigest()==old['sha256']
if a.inspect:
    print(json.dumps(dict(current={k:old[k] for k in ('id','room_rom_id','build','version','sha256','file_size','published')},
                          retained_releases=[{k:r[k] for k in ('id','build','version','sha256')} for r in releases],
                          stored_file_verified=True),indent=2));raise SystemExit(0)
assert a.stage,'Stage directory required'
stage=a.stage.resolve();m=json.loads((stage/'manifest.json').read_text())
blob=(stage/'MEGALEMM.UZE').read_bytes();digest=hashlib.sha256(blob).hexdigest()
assert digest==m['sha256'] and len(blob)==m['file_size']
assert m['room_rom_id']=='MEGALEM1' and m['expected_current_sha256']==old['sha256']
assert m['build']>max([old['build'],*[r['build'] for r in releases]])
UzeNetApplication._validate_uze_blob(blob)
embedded=UzeNetApplication._validate_uzenet_release_identity(blob,m['room_rom_id'],m['build'])
for key,limit,required in (('title',80,True),('version',32,False),('description',240,False),('release_notes',1000,False)):
    assert UzeNetApplication._validate_rom_text(m[key],key,limit,required)==m[key]
UzeNetApplication._validate_rom_file_name('MEGALEMM.UZE')
proofs={}
for name in ('game-results','disconnect-results','visual-results','hud-results','scanout-results'):
    proof=json.loads((stage/(name+'.json')).read_text())
    assert proof.get('passed',name=='scanout-results') and proof['rom_sha256']==digest,name
    proofs[name]=proof
game=proofs['game-results'];assert game['matched_ticks']>=100 and game['natural_finish'] and game['session_closed']
assert all(game['preview_checked'])
assert all(s['gap_bytes']>=16 for s in game['stacks']+game['load_stacks'])
dc=proofs['disconnect-results'];assert dc['disconnect_detected'] and dc['session_closed'] and dc['matched_ticks']>=100
assert proofs['hud-results']['all_14_skills'] and proofs['hud-results']['secondary_notice_and_expiry_cases']==4
assert proofs['scanout-results']['uart_cases']==25600 and proofs['scanout-results']['body_cycles']==88
with store.connect() as db:
    actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
    assert actor,'Publishing account missing'
if not a.publish:
    print(json.dumps(dict(ready=True,replace_id=old['id'],old_build=old['build'],new_build=m['build'],
                          sha256=digest,file_size=len(blob),embedded_identity=embedded,previous_release_retained=True)))
    raise SystemExit(0)
backup=stage/'accounts-before.db'
with backup.open('xb'):pass
backup.chmod(0o600)
with sqlite3.connect(store.database_path) as src,sqlite3.connect(backup) as dst:src.backup(dst)
target=roms/('megalemmings-'+digest+'.uze')
with target.open('xb') as f:f.write(blob);f.flush();os.fsync(f.fileno())
target.chmod(0o640);owner=roms.stat();os.chown(target,owner.st_uid,owner.st_gid)
try:
    result=store.update_official_rom(actor[0],old['id'],m['room_rom_id'],m['build'],m['title'],m['version'],
        m['description'],m['release_notes'],'MEGALEMM.UZE',target.name,len(blob),digest,'local-deploy')
except BaseException:
    target.unlink();raise
retained=store.list_official_rom_releases(result['id'])
assert any(r['sha256']==old['sha256'] for r in retained),'Previous release missing from history'
report={k:result[k] for k in ('id','room_rom_id','build','version','sha256','published','file_size')}
report.update(download_url=f'https://uzenet.us/api/roms/{result["id"]}/download',
              previous_sha256=old['sha256'],previous_release_retained=True,retained_release_count=len(retained))
(stage/'publication.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
