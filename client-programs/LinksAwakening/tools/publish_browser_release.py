"""Run on uzenet.us against the uploaded, reviewed staging directory.

Default is read-only preflight; --publish installs the browser helper and adds
one catalog release through the site's validation, history and audit methods.
No service restart, credentials, or existing ROM releases are changed.
"""
import hashlib,json,os,sqlite3,sys
from pathlib import Path

stage=Path(sys.argv[1]).resolve()
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication

digest=lambda b:hashlib.sha256(b).hexdigest()
m=json.loads((stage/'manifest.json').read_text())
blob=(stage/'LINKAWAK.UZE').read_bytes()
assert m['room_rom_id']=='LADXCO01' and m['build']==1
assert digest(blob)==m['sha256'] and len(blob)==m['file_size']
assert len(m['files'])==56
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,m['room_rom_id'],m['build'])
test=json.loads((stage/'browser-staged.json').read_text())
assert test['passed'] and test['installed_files']==56 and not test['errors']
assert test['gameplay']['screen']==4 and test['gameplay']['opening_phase']==3
assert not test['gameplay']['live_error'] and not test['gameplay']['music_underruns']
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id(m['room_rom_id'],include_unpublished=True)
if old and old['sha256']==m['sha256']:
    assert old['published']
    print(json.dumps({'unchanged':True,'id':old['id'],'sha256':old['sha256']}));sys.exit(0)
assert old is None,'An existing release needs review before replacement'
assert not store.find_official_rom_release_by_sha256(m['sha256'])
with store.connect() as db:
    actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
assert actor,'Deployment publishing account not found'
web=Path('/opt/uzenet/uzenet-site/try')
for name in ('index.html','library.js'):
    before=stage/('index.before.html' if name=='index.html' else 'library.before.js')
    assert (web/name).read_bytes()==before.read_bytes(),f'{name} changed after staging'
assert not (web/'sd-files.js').exists(),'Helper already exists; review before replacing'
if '--publish' not in sys.argv:
    print(json.dumps({'ready':True,'sha256':m['sha256'],'files':56,'bytes':len(blob)}));sys.exit(0)
backup=stage/'accounts-before.db'
assert not backup.exists(),'Prior attempt exists; inspect before retrying'
with sqlite3.connect(store.database_path) as source,sqlite3.connect(backup) as target:source.backup(target)
backup.chmod(0o600)
roms=Path('/var/lib/uzenet/roms');target=roms/('linksawakening-'+m['sha256']+'.uze')
with target.open('xb') as f:f.write(blob);f.flush();os.fsync(f.fileno())
target.chmod(0o640);owner=roms.stat();os.chown(target,owner.st_uid,owner.st_gid)
for name in ('sd-files.js','library.js','index.html'):
    temp=web/('.'+name+'.ladx-staged')
    with temp.open('xb') as f:f.write((stage/name).read_bytes());f.flush();os.fsync(f.fileno())
    temp.chmod(0o644);os.replace(temp,web/name)
result=store.create_official_rom(actor[0],m['room_rom_id'],m['build'],m['title'],m['version'],m['description'],m['release_notes'],m['file_name'],target.name,len(blob),m['sha256'],'local-deploy')
(stage/'published.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps({'id':result['id'],'published':result['published'],'sha256':result['sha256'],'url':'https://uzenet.us/try/'}))
