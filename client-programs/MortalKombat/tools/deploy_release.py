"""Server-side, audited publication of the verified build; preflight by default."""
import hashlib,json,os,sqlite3,sys
from pathlib import Path

stage=Path(sys.argv[1]).resolve()
m=json.loads((stage/'manifest.json').read_text())
blob=(stage/'MORTALK1.UZE').read_bytes()
digest=hashlib.sha256(blob).hexdigest()
assert digest==m['sha256'] and len(blob)==m['size']
assert m['room_rom_id']=='MKSCALE1' and m['build']>m['previous_build']
verified=json.loads((stage/'local-published.json').read_text())
assert verified['sha256']==digest and set(verified['passed_checks'])==set(m['required_checks'])
validation=json.loads((stage/'validation.json').read_text())
assert validation['passed'] and validation['complete'] and validation['rom_sha256']==digest
for name in verified['passed_checks']:
    report=json.loads((stage/(name+'-checks.json')).read_text())
    assert report['passed'] and report['rom_sha256']==digest
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,m['room_rom_id'],m['build'])
store=AccountStore.__new__(AccountStore)
store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id(m['room_rom_id'],include_unpublished=True)
assert old and old['id']==24 and old['published']
if old['sha256']==digest and old['build']==m['build']:
    print(json.dumps(dict(unchanged=True,id=24,build=m['build'],sha256=digest)))
    raise SystemExit(0)
assert old['build']==m['previous_build'] and old['sha256']==m['previous_sha256'],'Catalog changed'
assert not store.find_official_rom_release_by_sha256(digest)
assert m['build']>max(r['build'] for r in store.list_official_rom_releases(old['id']))
with store.connect() as db:
    actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
    assert actor
if '--publish' not in sys.argv:
    print(json.dumps(dict(ready=True,id=24,build=m['build'],sha256=digest,bytes=len(blob))))
    raise SystemExit(0)
backup=stage/'accounts-before.db'
assert not backup.exists(),'Prior attempt exists; inspect before retrying'
with sqlite3.connect(store.database_path) as src,sqlite3.connect(backup) as dst:
    src.backup(dst)
backup.chmod(0o600)
(stage/'previous.json').write_text(json.dumps(old,indent=2))
roms=Path('/var/lib/uzenet/roms')
target=roms/('mortalkombat-'+digest+'.uze')
with target.open('xb') as f:
    f.write(blob);f.flush();os.fsync(f.fileno())
target.chmod(0o640)
owner=roms.stat();os.chown(target,owner.st_uid,owner.st_gid)
result=store.update_official_rom(actor[0],old['id'],m['room_rom_id'],m['build'],m['title'],m['version'],
    old['description'],m['release_notes'],m['file_name'],target.name,len(blob),digest,'local-deploy')
assert result['published'] and result['sha256']==digest
(stage/'published.json').write_text(json.dumps(result,indent=2))
print(json.dumps(dict(published=True,id=24,build=m['build'],sha256=digest)))
