"""Publish a reviewed staged release using the site's validation and audit methods.

Run on the server with the staging directory as argv[1]. Defaults to read-only
preflight; --publish creates the release. Never changes running services.
"""
from pathlib import Path
import hashlib, json, os, sqlite3, sys

stage = Path(sys.argv[1]).resolve()
sys.path.insert(0, '/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication

m = json.loads((stage / 'manifest.json').read_text())
blob = (stage / 'ZOMBNET.UZE').read_bytes()
digest = hashlib.sha256(blob).hexdigest()
assert digest == m['sha256']
assert m['room_rom_id'] == 'ZOMBNET1' and m['build'] == 12
fixture = json.loads((stage/'browser-fixture.json').read_text())
assert fixture['test_error']==0 and fixture['test_phase']==6 and fixture['test_stack_gap']>=24
assert fixture['test_tiles']==51200 and fixture['test_cache_checks']==24
for count in (2,4):
    result=json.loads((stage/('network-'+str(count)+'.json')).read_text())
    assert result['passed'] and result['players']==count and result['uart_overruns']==0
    assert result['lost_reply_recovered'] and result['local_simulation_continued_during_stall']
    assert min(result['stack_gap'])>=24
    assert all(s['error']==0 for s in result['net'])
    if count==4:assert result['host_left'] and result['staggered_late_joins']
respawn=json.loads((stage/'respawn.json').read_text())
assert respawn['passed'] and respawn['score_preserved'] and respawn['automatic_respawn']
# This ROM-only release uses the already deployed live-room protocol.
for count in (2,4):
    web=json.loads((stage/('browser-'+str(count)+'.json')).read_text())
    assert web['passed'] and web['rom_sha256']==digest and web['players']==count
    assert web['solo_wait_start'] and web['late_joins'] and web['host_departure'] and web['seat_rejoin']
    assert web['shared_pickups_seen'] and web['players_moved']==count
    visual=json.loads((stage/('visual-'+str(count)+'.json')).read_text())
    assert len(visual)==count and all(v['samples']>=500 and v['black']==0 for v in visual)
profile=json.loads((stage/'profile-live32.json').read_text());assert not profile['error'] and profile['stack_gap']>=24
local=json.loads((stage/'play-test.json').read_text());assert len(local)==2 and min(s['stack_gap'] for s in local)>=24
UzeNetApplication._validate_uze_blob(blob)
# Legacy images without UZROMID1 remain valid; preserve the tested bytes.
UzeNetApplication._validate_uzenet_release_identity(blob, m['room_rom_id'], m['build'])
store = AccountStore.__new__(AccountStore)
store.database_path = '/var/lib/uzenet/accounts.db'
old = store.get_official_rom_by_room_id(m['room_rom_id'], include_unpublished=True)
assert old and old['id'] == 18 and old['published']
if old['sha256'] == digest and old['build'] == m['build']:
    print(json.dumps({'id': old['id'], 'unchanged': True, 'sha256': digest}))
    raise SystemExit(0)
assert old['build'] == 11 and old['sha256'] == 'c296999eca083878594af6b477cd42a7029bad784d2b6077f4f7e6fed423bf4c', 'Catalog changed; review required'
assert not store.find_official_rom_release_by_sha256(digest)
with store.connect() as db:
    actor = db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
    assert actor, 'Publishing account not found'
if '--publish' not in sys.argv:
    print(json.dumps({'ready': True, 'title': m['title'], 'sha256': digest, 'bytes': len(blob)}))
    raise SystemExit(0)

backup = stage / 'accounts-before.db'
assert not backup.exists(), 'Prior attempt exists; inspect before retrying'
with sqlite3.connect(store.database_path) as source_db, sqlite3.connect(backup) as target_db:
    source_db.backup(target_db)
backup.chmod(0o600)
roms = Path('/var/lib/uzenet/roms')
target = roms / ('zombienator-' + digest + '.uze')
with target.open('xb') as output:
    output.write(blob)
target.chmod(0o640)
owner = roms.stat(); os.chown(target, owner.st_uid, owner.st_gid)
try:
    result = store.update_official_rom(actor[0], old['id'], m['room_rom_id'], m['build'], m['title'],
        m['version'], m['description'], m['release_notes'], m['file_name'],
        target.name, len(blob), digest, 'local-deploy')
except BaseException:
    target.unlink()
    raise
(stage / 'published.json').write_text(json.dumps(result, indent=2) + '\n')
print(json.dumps({'id': result['id'], 'published': result['published'], 'sha256': digest}))
