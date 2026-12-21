"""Run on the UzeNet host. Read-only preflight unless --publish is supplied."""
from pathlib import Path
import argparse
import hashlib
import json
import os
import sqlite3
import sys
import zipfile

p = argparse.ArgumentParser()
p.add_argument('stage', type=Path)
p.add_argument('--publish', action='store_true')
a = p.parse_args()
stage = a.stage.resolve()
m = json.loads((stage / 'manifest.json').read_text())
blob = (stage / 'GAW.UZE').read_bytes()
digest = hashlib.sha256(blob).hexdigest()
assert m['room_rom_id'] == 'GAWCO001' and m['build'] == 1
assert m['sha256'] == digest and m['bytes'] == len(blob)
proof = json.loads((stage / 'validation.json').read_text())
assert proof['passed'] and proof['sha256'] == digest
assert proof['gameplay_and_streamed_banks_unchanged']
archive = (stage / m['source_file']).read_bytes()
assert hashlib.sha256(archive).hexdigest() == m['source_sha256']
with zipfile.ZipFile(stage / m['source_file']) as z:
    assert z.testzip() is None
    for name, expected in m['source_files'].items():
        assert hashlib.sha256(z.read(name)).hexdigest() == expected, name

sys.path.insert(0, '/opt/uzenet/uzenet-api')
from account_store import AccountStore
from app import UzeNetApplication

UzeNetApplication._validate_uze_blob(blob)
assert UzeNetApplication._validate_uzenet_release_identity(blob, m['room_rom_id'], m['build'])
store = AccountStore.__new__(AccountStore)
store.database_path = '/var/lib/uzenet/accounts.db'
old = store.get_official_rom_by_room_id(m['room_rom_id'], include_unpublished=True)
if old and old['sha256'] == digest and old['build'] == m['build']:
    assert old['published']
    print(json.dumps(dict(id=old['id'], published=True, unchanged=True, sha256=digest)))
    raise SystemExit(0)
assert old is None, 'An existing catalog entry requires explicit update staging'
assert not store.find_official_rom_release_by_sha256(digest)
with store.connect() as db:
    actor = db.execute("SELECT u.id FROM users u JOIN account_founders f ON f.user_id=u.id WHERE u.display_name='D3thAdd3r'").fetchone()
    assert actor, 'Publishing account not found'
    assert not db.execute('SELECT id FROM official_roms WHERE file_name=?', ('GAW.UZE',)).fetchone()
if not a.publish:
    print(json.dumps(dict(ready=True, title=m['title'], build=m['build'], bytes=len(blob), sha256=digest)))
    raise SystemExit(0)

backup = stage / 'accounts-before.db'
with backup.open('xb'):
    pass
backup.chmod(0o600)
with sqlite3.connect(store.database_path) as src, sqlite3.connect(backup) as dst:
    src.backup(dst)
roms = Path('/var/lib/uzenet/roms')
target = roms / ('golden-axe-warrior-' + digest + '.uze')
source_target = Path('/opt/uzenet/uzenet-site/try') / m['source_file']
created = []
try:
    for path, data, mode in ((source_target, archive, 0o644), (target, blob, 0o640)):
        if path.exists():
            assert path.read_bytes() == data
        else:
            with path.open('xb') as f:
                f.write(data)
            created.append(path)
            path.chmod(mode)
            if path == target:
                owner = roms.stat()
                os.chown(path, owner.st_uid, owner.st_gid)
    result = store.create_official_rom(actor[0], m['room_rom_id'], m['build'], m['title'],
        m['version'], m['description'], m['release_notes'], 'GAW.UZE', target.name,
        len(blob), digest, 'local-deploy')
except BaseException:
    for path in reversed(created):
        path.unlink()
    raise
(stage / 'published.json').write_text(json.dumps(result, indent=2) + '\n')
print(json.dumps(dict(id=result['id'], published=result['published'], build=result['build'],
    sha256=digest, download_url='/api/roms/' + str(result['id']) + '/download')))
