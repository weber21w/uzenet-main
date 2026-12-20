"""Publish the validated ROM through the server's catalog and release history."""
from pathlib import Path
import hashlib, json, os, sqlite3, sys

release=Path(__file__).resolve().parent
sys.path.insert(0,'/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication

manifest=json.loads((release/'manifest.json').read_text())
test=json.loads((release/'results.json').read_text())
blob=(release/'BlockAttackNet.uze').read_bytes()
digest=hashlib.sha256(blob).hexdigest()
assert manifest['build']==2 and manifest['room_id']=='BLKATK01'
assert digest==manifest['sha256']==test['sha256'] and len(blob)==manifest['file_size']
assert test['passed'] and len(test['latency_fields'])==4 and max(test['latency_fields'])<=3
assert test['local_steps_while_peer_paused']==30 and min(test['stack_untouched'])>128
assert all(p['phase']==5 and not p['failed'] and p['captured']>1000 for p in test['final'])
assert all(p['phase']==5 and not p['failed'] and p['captured']>100 for p in test['rematch'])
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob,'BLKATK01',2)
store=AccountStore.__new__(AccountStore)
store.database_path='/var/lib/uzenet/accounts.db'
previous=store.get_official_rom_by_room_id('BLKATK01',include_unpublished=True)
assert previous and previous['id']==5 and previous['published']
if previous['sha256']==digest:
    print(json.dumps({'id':5,'unchanged':True}))
    raise SystemExit(0)
assert previous['build']==1 and previous['sha256']=='ea88fa02873b6db9827233da493bda1077e359b8c89d94bb8bb4da11dd943ee6', 'Catalog changed since reviewed build 1'
with store.connect() as db:
    actor=db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
    assert actor
if '--check' in sys.argv:
    print(json.dumps({'validated':True,'previous_build':1,'build':2,'sha256':digest}))
    raise SystemExit(0)
backup=release/'accounts-before.db'
assert not backup.exists()
os.umask(0o077)
with sqlite3.connect(store.database_path) as source, sqlite3.connect(backup) as dest:
    source.backup(dest)
backup.chmod(0o600)
directory=Path('/var/lib/uzenet/roms')
target=directory/('block-'+digest+'.uze')
with target.open('xb') as output: output.write(blob)
target.chmod(0o640)
owner=directory.stat();os.chown(target,owner.st_uid,owner.st_gid)
try:
    result=store.update_official_rom(actor[0],5,'BLKATK01',2,previous['title'],
        '2026-10-24 build 2',previous['description'],
        'Local controls and each player\'s board advance immediately, independently of network round trips. Reliable owner records reproduce the opponent board and verify state fingerprints. Incoming normal/gray garbage retains its attack pipeline and is applied on the recipient\'s recorded timeline. Tested one-field local cursor response in two native emulators, continued local play with a peer paused for 30 fields, matching board fingerprints, and rematching. Includes original graphics, music, mouse support and local versus. Both consoles require build 2 and provisioned UART-v4 firmware at 115200 baud. Physical hardware and browser timing remain unverified.',
        'BlockAttackNet.uze',target.name,len(blob),digest,'local-deploy')
except BaseException:
    target.unlink()
    raise
(release/'result.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps({'id':result['id'],'sha256':digest,'published':result['published']}))
