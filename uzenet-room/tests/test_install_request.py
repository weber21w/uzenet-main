#!/usr/bin/env python3
"""Published-build selection and durable, device-scoped queue semantics."""
import hashlib
import json
import os
from pathlib import Path
import sqlite3
import shutil
import subprocess
import sys
import tempfile
import zlib

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'boot'))
sys.path.insert(0, str(Path(__file__).resolve().parent))
from request_install import request_install, QUEUED, MISSING, CHANGED, BUSY, INVALID
from test_boot_stream import rom


def create_catalog(database, directory, image, build=42):
    directory.mkdir(exist_ok=True)
    (directory / 'immutable-release.uze').write_bytes(image)
    with sqlite3.connect(database) as db:
        db.execute('CREATE TABLE IF NOT EXISTS official_roms(room_rom_id TEXT PRIMARY KEY, '
                   'build INTEGER,title TEXT,version TEXT,description TEXT,file_name TEXT,'
                   'stored_name TEXT,file_size INTEGER,sha256 TEXT,published INTEGER,created_at INTEGER,updated_at INTEGER)')
        db.execute('INSERT OR REPLACE INTO official_roms(room_rom_id,build,title,version,description,'
                   'file_name,stored_name,file_size,sha256,published,created_at,updated_at) '
                   'VALUES(?,?,?,?,?,?,?,?,?,?,?,?)',
                   ('TESTROM1', build, 'Test ROM', '42', '', 'TEST.UZE', 'immutable-release.uze',
                    len(image), hashlib.sha256(image).hexdigest(), 1, 1, 1))


def main():
    with tempfile.TemporaryDirectory(prefix='install-request-') as temporary:
        temp = Path(temporary)
        database, directory, root = temp/'accounts.db', temp/'roms', temp/'jobs'
        os.environ.update(UZENET_DB_PATH=str(database), UZENET_ROM_DIR=str(directory), UZENET_BOOT_ROOT=str(root))
        data = rom(513).ljust(61952, b'\xff') + bytes(range(256)) * 600
        create_catalog(database, directory, data)
        request = lambda build=42, id='TESTROM1', fingerprint='ab'*32: request_install(1, fingerprint, id, build)
        for build, status in ((0, 2), (41, 2), (42, 1), (43, 3), (0xffffffff, 3)):
            assert request_install(1, 'ab'*32, 'TESTROM1', build, check=True) == (status, 42)
            assert not root.exists(), 'check mutated the job queue'
        assert request(id='UNKNOWN1') == (MISSING, 0)
        assert request(41) == (CHANGED, 42) and not root.exists()
        assert request(id='../badid') == (INVALID, 0)
        assert request() == (QUEUED, 42)
        device = root/'1'/('ab'*32)
        pending = device/'pending'
        assert (pending/'rom.uze').read_bytes() == data
        assert (pending/'filename').read_text() == 'TEST.UZE'
        assert (pending/'mode').read_text() == 'p'
        inode = pending.stat().st_ino
        assert request() == (QUEUED, 42) and pending.stat().st_ino == inode
        assert request(fingerprint='cd'*32) == (QUEUED, 42)
        assert not list(device.glob('archive-*'))
        pending.rename(device/'active')
        for result in ('unknown-do-not-retry-automatically', 'rejected', 'installed-program-accepted'):
            (device/'active/result').write_text(result)
            assert request() == (BUSY, 42), 'same build must not replay after consumption'
        create_catalog(database, directory, data, 43)
        assert request(42) == (CHANGED, 43)
        (device/'active/result').write_text('unknown-do-not-retry-automatically')
        assert request(43) == (BUSY, 43)
        (device/'active/result').write_text('installed-program-accepted')
        assert request(43) == (QUEUED, 43)
        assert len(list(device.glob('archive-*'))) == 1
        assert json.loads((pending/'request').read_bytes())['build'] == 43
        # Never rename an incompatible original name or open a symlink/path.
        for column, value in (('file_name', 'TOO-LONG-NAME.UZE'), ('stored_name', '../escape.uze'),
                              ('sha256', '00'*32), ('file_size', len(data)+1)):
            create_catalog(database, directory, data, 44)
            with sqlite3.connect(database) as db:
                db.execute(f'UPDATE official_roms SET {column}=?', (value,))
            assert request(44) == (INVALID, 44)
            assert json.loads((pending/'request').read_bytes())['build'] == 43
        create_catalog(database, directory, data, 44)
        # Browser actions are consumed immediately, never deferred to a later L.
        assert request_install(1, 'aa'*32, 'TESTROM1', 44, source_crc=0x12345678) == (QUEUED, 44)
        interactive = root/'1'/('aa'*32)
        assert not (interactive/'pending').exists() and (interactive/'active').is_dir()
        assert json.loads((interactive/'active/request').read_text())['source_crc32'] == 0x12345678
        assert request_install(1, 'aa'*32, 'TESTROM1', 44, source_crc=0x12345678) == (BUSY, 44)
        with sqlite3.connect(database) as db:
            db.execute('UPDATE official_roms SET published=0')
        assert request(44) == (MISSING, 0)
        # Imported executable inventory remains checkable/installable by ID.
        with sqlite3.connect(database) as db:
            db.execute('CREATE TABLE rom_files(id TEXT,build INTEGER,file_name TEXT,stored_name TEXT,file_size INTEGER,crc32 INTEGER)')
            db.execute('INSERT INTO rom_files VALUES(?,?,?,?,?,?)',
                       ('IMPORT01', 2, 'IMPORT.UZE', 'immutable-release.uze', len(data), zlib.crc32(data)))
        assert request_install(1, 'ef'*32, 'IMPORT01', 1, check=True) == (2, 2)
        assert request_install(1, 'ef'*32, 'IMPORT01', 2) == (QUEUED, 2)
        assert (root/'1'/('ef'*32)/'pending/filename').read_text() == 'IMPORT.UZE'
        # Exercise the flat installed layout, not only source-tree imports.
        installed = temp/'installed'
        installed.mkdir()
        for source in (ROOT/'queue_boot.py', ROOT/'boot/request_install.py', ROOT/'boot/unfs_fat.py'):
            shutil.copy2(source, installed/source.name)
        result = subprocess.run([sys.executable, str(installed/'request_install.py'),
                                 '1', 'fe'*32, 'IMPORT01', '2', '4'],
                                cwd=temp, check=True, capture_output=True)
        assert result.stdout == b'\0\2\0\0\0' and not result.stderr
    print('PASS: published exact build, large complete file/name, device isolation, idempotent pending, '
          'completed-job archival, uncertain-job no replay, invalid releases leave queue intact')


if __name__ == '__main__':
    main()
