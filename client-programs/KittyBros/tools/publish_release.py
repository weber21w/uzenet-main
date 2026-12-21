"""Run on uzenet.us: preflight by default; --publish updates the audited release."""
from pathlib import Path
import fcntl
import hashlib
import json
import os
import shutil
import sqlite3
import sys

stage=Path(sys.argv[1]).resolve()
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication

lock=open('/tmp/uzenet-deploy.lock','w')
fcntl.flock(lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
m=json.loads((stage/'manifest.json').read_text())
blob=(stage/m['file_name']).read_bytes()
digest=hashlib.sha256(blob).hexdigest()
assert m['room_rom_id']=='KITTYBR1' and m['build']==2 and m['title']=='KittyBros'
assert digest==m['sha256']=='3cfa7a389b4936922cc7148a1439b6c08f33ff6db3a288cf7db430b5d4e176f2'
assert len(blob)==m['file_size']
timing=json.loads((stage/'timing-results.json').read_text())
assert timing['rom_sha256']==digest and len(timing['records'])==536
assert not any(r['missed'] for r in timing['records'])
assert max(r['ram_tiles'] for r in timing['records'])==44
assert hashlib.sha256((stage/'source.tar.gz').read_bytes()).hexdigest()==m['source_sha256']
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,m['room_rom_id'],m['build'])
store=AccountStore.__new__(AccountStore)
store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id(m['room_rom_id'],include_unpublished=True)
if old and old['sha256']==digest and old['build']==2:
    print(json.dumps(dict(id=old['id'],published=old['published'],unchanged=True,sha256=digest)))
    raise SystemExit(0)
assert old and old['id']==31 and old['build']==1 and old['published'],'Catalog changed since inspection'
assert old['sha256']=='9f3717ac3dcf38df025200b8b57116e365ef398e6f6a23eac85a987eab4a79e3'
assert not store.find_official_rom_release_by_sha256(digest)
with store.connect() as db:
    actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
    assert actor,'Publishing account not found'
    assert not db.execute('SELECT id FROM official_roms WHERE lower(file_name)=lower(?) AND id<>31',(m['file_name'],)).fetchone()
    maximum=db.execute('SELECT MAX(build) FROM official_rom_releases WHERE rom_id=31').fetchone()[0]
    assert maximum==1,'Release history changed since inspection'
roms=Path('/var/lib/uzenet/roms')
target=roms/('kittybros-'+digest+'.uze')
downloads=Path('/opt/uzenet/uzenet-site/downloads/kittybros-build2')
assert not target.exists() and not downloads.exists()
if '--publish' not in sys.argv:
    print(json.dumps(dict(ready=True,title=m['title'],build=2,previous_build=old['build'],bytes=len(blob),sha256=digest)))
    raise SystemExit(0)

os.umask(0o077)
backup=stage/'accounts-before.db'
assert not backup.exists(),'Prior attempt exists; inspect before retrying'
with sqlite3.connect(store.database_path) as source,sqlite3.connect(backup) as destination:
    source.backup(destination)
backup.chmod(0o600)
copied=[]
created=False
try:
    downloads.mkdir();downloads.chmod(0o755)
    for name in ['source.tar.gz','source-sha256.json','timing-summary.json','timing-results.json','validation.json','manifest.json']:
        file=downloads/name
        shutil.copyfile(stage/name,file);file.chmod(0o644);copied.append(file)
    with target.open('xb') as output:
        output.write(blob);output.flush();os.fsync(output.fileno())
    created=True
    target.chmod(0o640)
    owner=roms.stat();os.chown(target,owner.st_uid,owner.st_gid)
    result=store.update_official_rom(actor[0],31,m['room_rom_id'],2,m['title'],m['version'],
        m['description'],m['release_notes'],m['file_name'],target.name,len(blob),digest,'local-deploy')
except BaseException:
    # An exception after SQLite commit must not remove a now-selected ROM.
    selected=store.get_official_rom(31)
    if selected and selected['sha256']==digest:
        print('Catalog already selects this digest; preserving release files for verification.',file=sys.stderr)
        raise
    if created:target.unlink()
    for file in copied:file.unlink()
    if downloads.exists():downloads.rmdir()
    raise
(stage/'published.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps(dict(id=result['id'],published=result['published'],build=result['build'],
    sha256=digest,url=f'https://uzenet.us/api/roms/{result["id"]}/download')))
