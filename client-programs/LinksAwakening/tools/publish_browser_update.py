"""Reviewed full overworld build 5 update; preflight unless --publish is supplied."""
import hashlib,json,os,sqlite3,sys
from pathlib import Path
stage=Path(sys.argv[1]).resolve();sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication
m=json.loads((stage/'manifest.json').read_text());blob=(stage/'LINKAWAK.UZE').read_bytes()
assert m['room_rom_id']=='LADXCO01' and m['build']==5
assert hashlib.sha256(blob).hexdigest()==m['sha256'] and len(blob)==m['file_size']
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,m['room_rom_id'],m['build'])
test=json.loads((stage/'browser-staged.json').read_text())
assert test['passed'] and test['title_choices_verified'] and test['installed_files']==30 and test['exploration_toggle_verified'] and not test['errors']
world=json.loads((stage/'overworld-results.json').read_text())
assert world['passed'] and world['world_rooms']==256 and len(set(world['visited']))==256
smoke=json.loads((stage/'overworld-smoke-results.json').read_text())
assert smoke['passed'] and smoke['destination_edges'] and smoke['diagonal_corner'] and smoke['stack_guard_untouched_bytes']>=64
store=AccountStore.__new__(AccountStore);store.database_path='/var/lib/uzenet/accounts.db'
old=store.get_official_rom_by_room_id('LADXCO01',include_unpublished=True)
assert old and old['id']==26 and old['published']
if old['build']==5 and old['sha256']==m['sha256']:
    print(json.dumps({'unchanged':True,'id':26,'sha256':m['sha256']}));sys.exit(0)
assert old['build']==4 and old['sha256']=='01452bad169578c13b608180606d00b95c6f3348a905bce4787c17923e195825','Current release changed; review required'
with store.connect() as db:
    actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
assert actor
assert Path('/opt/uzenet/uzenet-site/try/sd-files.js').read_bytes()==(stage/'sd-files.js').read_bytes()
if '--publish' not in sys.argv:
    print(json.dumps({'ready':True,'build':5,'bytes':len(blob),'sha256':m['sha256']}));sys.exit(0)
backup=stage/'accounts-before.db';assert not backup.exists(),'Prior attempt exists; inspect first'
with sqlite3.connect(store.database_path) as source,sqlite3.connect(backup) as target:source.backup(target)
backup.chmod(0o600)
roms=Path('/var/lib/uzenet/roms');target=roms/('linksawakening-'+m['sha256']+'.uze')
with target.open('xb') as f:f.write(blob);f.flush();os.fsync(f.fileno())
target.chmod(0o640);owner=roms.stat();os.chown(target,owner.st_uid,owner.st_gid)
result=store.update_official_rom(actor[0],26,m['room_rom_id'],5,m['title'],m['version'],m['description'],m['release_notes'],m['file_name'],target.name,len(blob),m['sha256'],'local-deploy')
(stage/'published.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps({'id':26,'build':5,'published':result['published'],'sha256':result['sha256']}))


