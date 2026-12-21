"""Explicit user-requested LADX build reset; run on uzenet.us.

Read-only unless --publish is supplied. Archive this game's old release epoch
and preserve its files; normal AccountStore monotonic update rules stay intact.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import sqlite3
import sys
import time

p = argparse.ArgumentParser()
p.add_argument('stage', type=Path)
p.add_argument('--publish', action='store_true')
a = p.parse_args()
stage = a.stage.resolve()
sys.path.insert(0, '/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication

m = json.loads((stage / 'manifest.json').read_text())
before = json.loads((stage / 'catalog-before.json').read_text())['rom']
validation = json.loads((stage / 'validation.json').read_text())
browser = json.loads((stage / 'browser-staged.json').read_text())
blob = (stage / 'LINKAWAK.UZE').read_bytes()
digest = hashlib.sha256(blob).hexdigest()
assert m['room_rom_id'] == 'LADXCO01' and m['build'] == 1
assert m['version'] == 'Co-op prototype 1'
assert digest == m['sha256'] == validation['sha256']
assert len(blob) == m['file_size'] and len(m['files']) == 55
assert validation['passed'] and validation['build'] == 1
assert validation['source_local_build'] == 22 and all(validation['checks'].values())
assert browser['passed'] and browser['installed_files'] == 55 and not browser['errors']
assert browser['title_choices_verified'] and browser['dungeon_sets_verified'] == 10
assert browser['gameplay']['screen'] == 4 and not browser['gameplay']['live_error']
UzeNetApplication._validate_uze_blob(blob)
UzeNetApplication._validate_uzenet_release_identity(blob, m['room_rom_id'], 1)

store = AccountStore.__new__(AccountStore)
store.database_path = '/var/lib/uzenet/accounts.db'
old = store.get_official_rom_by_room_id('LADXCO01', include_unpublished=True)
assert old and old['id'] == before['id'] == 26 and old['published']
if old['build'] == 1 and old['sha256'] == digest:
    print(json.dumps(dict(unchanged=True, id=26, build=1, sha256=digest)))
    sys.exit(0)
assert old['build'] == before['build'] == 5
assert old['sha256'] == before['sha256'] == 'ef81ca5e3909c8862656d8f871c4070ce63ee9b0b5608824d69bcea261a3a65c'
with store.connect() as db:
    actor = db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
assert actor
if not a.publish:
    print(json.dumps(dict(ready=True, id=26, old_build=5, build=1, sha256=digest, bytes=len(blob), assets=55)))
    sys.exit(0)

backup = stage / 'accounts-before-build-reset.db'
archive = stage / 'archived-release-epoch.json'
assert not backup.exists() and not archive.exists(), 'Inspect the prior attempt before retrying'
with sqlite3.connect(store.database_path) as src, sqlite3.connect(backup) as dst:
    src.backup(dst)
backup.chmod(0o600)

roms = Path('/var/lib/uzenet/roms')
target = roms / ('linksawakening-' + digest + '.uze')
if target.exists():
    assert hashlib.sha256(target.read_bytes()).hexdigest() == digest
else:
    temp = target.with_name('.' + target.name + '.staged')
    with temp.open('xb') as f:
        f.write(blob)
        f.flush()
        os.fsync(f.fileno())
    temp.chmod(0o640)
    owner = roms.stat()
    os.chown(temp, owner.st_uid, owner.st_gid)
    os.replace(temp, target)

now = int(time.time())
with store.connect() as db:
    db.execute('BEGIN IMMEDIATE')
    current = dict(db.execute('SELECT * FROM official_roms WHERE id=26').fetchone())
    assert current['build'] == before['build'] and current['sha256'] == before['sha256']
    assert current['room_rom_id'] == 'LADXCO01' and current['published']
    history = [dict(row) for row in db.execute('SELECT * FROM official_rom_releases WHERE rom_id=26 ORDER BY id')]
    assert any(row['sha256'] == before['sha256'] for row in history)
    # Private archive and DB backup make the explicitly requested reset recoverable.
    with archive.open('x', encoding='utf-8') as f:
        os.fchmod(f.fileno(), 0o600)
        json.dump(dict(reason='User explicitly requested reset build count to 1 then publish', archived_at=now, current=current, releases=history), f, indent=2)
        f.write('\n')
        f.flush()
        os.fsync(f.fileno())
    db.execute('DELETE FROM official_rom_releases WHERE rom_id=26')
    db.execute('INSERT INTO official_rom_releases(rom_id,room_rom_id,build,version,release_notes,file_name,stored_name,file_size,sha256,uploaded_by,created_at) VALUES(?,?,?,?,?,?,?,?,?,?,?)',
               (26, 'LADXCO01', 1, m['version'], m['release_notes'], m['file_name'], target.name, len(blob), digest, actor[0], now))
    db.execute('UPDATE official_roms SET build=?,title=?,version=?,description=?,release_notes=?,file_name=?,stored_name=?,file_size=?,sha256=?,uploaded_by=?,updated_at=? WHERE id=26',
               (1, m['title'], m['version'], m['description'], m['release_notes'], m['file_name'], target.name, len(blob), digest, actor[0], now))
    store._audit(db, 'admin.rom_development_build_reset', actor[0], 'local-deploy',
                 f'rom=26;room_rom_id=LADXCO01;old_build=5;build=1;sha256={digest};archived_releases={len(history)};archive={archive}')

result = store.get_official_rom(26)
assert result['build'] == 1 and result['sha256'] == digest and result['published']
receipt = {k: result[k] for k in ('id', 'room_rom_id', 'build', 'version', 'sha256', 'published')}
receipt.update(archived_releases=len(history), download_url='https://uzenet.us/api/roms/26/download', server_software_changed=False)
(stage / 'publication.json').write_text(json.dumps(receipt, indent=2) + '\n')
print(json.dumps(receipt, indent=2))
