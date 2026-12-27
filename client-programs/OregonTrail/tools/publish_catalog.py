#!/usr/bin/env python3
"""Publish a verified Oregon release, preserving catalog identity and history."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import sqlite3
import sys


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('release', type=Path)
    p.add_argument('--manifest', required=True, type=Path)
    p.add_argument('--backup', required=True, type=Path)
    p.add_argument('--actor', required=True, type=int)
    p.add_argument('--expected-build', type=int)
    p.add_argument('--expected-sha256')
    p.add_argument('--api-dir', default='/opt/uzenet/uzenet-api')
    p.add_argument('--database', default='/var/lib/uzenet/accounts.db')
    p.add_argument('--rom-dir', type=Path, default=Path('/var/lib/uzenet/roms'))
    a = p.parse_args()
    sys.path.insert(0, a.api_dir)
    from account_store import AccountStore
    from app import UzeNetApplication
    m = json.loads(a.manifest.read_text())
    assert m['room_rom_id'] == 'OREGON85' and m['file_name'] == 'OREGON85.UZE'
    data = (a.release / m['file_name']).read_bytes()
    assert len(data) == m['file_size'] and hashlib.sha256(data).hexdigest() == m['sha256']
    UzeNetApplication._validate_uze_blob(data)
    assert UzeNetApplication._validate_uzenet_release_identity(data, m['room_rom_id'], m['build'])
    validation = json.loads((a.release / 'validation.json').read_text())
    assert validation['status'] == 'PASS' and validation['rom_sha256'] == m['sha256']
    store = AccountStore.__new__(AccountStore)
    store.database_path = a.database
    old = store.get_official_rom_by_room_id(m['room_rom_id'], include_unpublished=True)
    with store.connect() as db:
        assert db.execute('SELECT 1 FROM account_founders WHERE user_id=?', (a.actor,)).fetchone()
        if old and old['build'] == m['build'] and old['sha256'] == m['sha256']:
            assert old['published'], 'Matching release exists but is unpublished'
            print(json.dumps({'id': old['id'], 'unchanged': True, 'published': True}))
            return
        if old:
            assert (old['build'], old['sha256']) == (a.expected_build, a.expected_sha256), 'Current release differs from reviewed predecessor'
            maximum = db.execute('SELECT COALESCE(MAX(build),0) FROM official_rom_releases WHERE rom_id=?', (old['id'],)).fetchone()[0]
            assert m['build'] > maximum and old['published']
        assert not a.backup.exists()
        fd = os.open(a.backup, os.O_CREAT | os.O_EXCL | os.O_WRONLY, 0o600)
        os.close(fd)
        with sqlite3.connect(a.backup) as backup:
            db.backup(backup)
    stored = 'oregontrail-' + str(m['build']) + '-' + m['sha256'][:16] + '.uze'
    target = a.rom_dir / stored
    owner = (a.rom_dir / old['stored_name'] if old else a.rom_dir).stat()
    with target.open('xb') as f:
        f.write(data)
        f.flush()
        os.fsync(f.fileno())
    target.chmod(0o640)
    if os.geteuid() == 0:
        os.chown(target, owner.st_uid, owner.st_gid)
    if old:
        row = store.update_official_rom(a.actor, old['id'], m['room_rom_id'], m['build'], m['title'], m['version'], m['description'], m['release_notes'], m['file_name'], stored, len(data), m['sha256'], 'maintenance')
    else:
        row = store.create_official_rom(a.actor, m['room_rom_id'], m['build'], m['title'], m['version'], m['description'], m['release_notes'], m['file_name'], stored, len(data), m['sha256'], 'maintenance')
    print(json.dumps({k: row[k] for k in ('id', 'room_rom_id', 'build', 'published', 'file_size', 'sha256')}))


if __name__ == '__main__':
    main()
