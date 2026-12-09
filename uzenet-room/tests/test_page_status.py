#!/usr/bin/env python3
"""Read-only release-history hints: no filename guessing or automatic writes."""
import os
from pathlib import Path
import sqlite3
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT/'boot'))
from page_status import available, status_tiles, estimate_tiles
from test_boot_stream import rom


def main():
    with tempfile.TemporaryDirectory(prefix='page-status-') as temporary:
        root = Path(temporary)
        database = root/'catalog.db'
        os.environ.update(UZENET_DB_PATH=str(database), UZENET_ROM_DIR=str(root))
        images = [rom(size) for size in (1, 2, 3)]
        checksums = [int.from_bytes(data[0x14e:0x152], 'little') for data in images]
        with sqlite3.connect(database) as db:
            db.execute('CREATE TABLE official_roms(id INTEGER,build INTEGER,published INTEGER,room_rom_id TEXT,stored_name TEXT,file_size INTEGER)')
            db.execute('CREATE TABLE official_rom_releases(rom_id INTEGER,room_rom_id TEXT,build INTEGER,stored_name TEXT,file_size INTEGER)')
            db.execute('INSERT INTO official_roms VALUES(1,42,1,?,?,?)', ('TESTROM1','42.uze',len(images[1])))
            for build, data in zip((41, 42, 43), images):
                name = f'{build}.uze'
                (root/name).write_bytes(data)
                db.execute('INSERT INTO official_rom_releases VALUES(1,?,?,?,?)',
                           ('TESTROM1', build, name, len(data)))
        before = {p.name: p.read_bytes() for p in root.iterdir()}
        assert [available(crc) for crc in checksums] == [True, False, False]
        assert not available(0xdeadbeef)
        tiles = lambda text: bytes(ord(c)-32 for c in text)
        assert status_tiles(checksums[0], 1000000) == tiles('+~ 2s')
        assert estimate_tiles(512, 1000000) == tiles('+~ 2s')
        assert estimate_tiles(61952, 1000000) == tiles('+~ 3s')
        assert estimate_tiles(45100544, 1000000) == tiles('+~16m')
        assert estimate_tiles(58*512, 519) == tiles('+~59s')
        assert estimate_tiles(59*512, 519) == tiles('+~ 1m')
        assert all(status_tiles(crc, 1000000) == bytes(5) for crc in checksums[1:]+[0xdeadbeef])
        assert {p.name: p.read_bytes() for p in root.iterdir()} == before
        # Estimate the replacement's complete file, not the old header's tiny
        # executable size. A sparse concatenated payload keeps this test cheap.
        with (root/'42.uze').open('r+b') as source:
            source.truncate(80_000_000)
        with sqlite3.connect(database) as db:
            db.execute('UPDATE official_roms SET file_size=80000000')
        assert status_tiles(checksums[0], 1000000) == tiles('+~28m')
        assert status_tiles(checksums[0], 800) == tiles('+~29h')
        os.environ['UZENET_BOOT_ESTIMATE_BYTES_PER_SECOND'] = '25000'
        assert status_tiles(checksums[0], 1000000) == tiles('+~55m')
        assert estimate_tiles(80_000_000, 1) == tiles('+>99d')
        assert estimate_tiles(80_000_000, 100) == tiles('+~10d')
        for bad in ('0', '-1', '4294967296', 'invalid'):
            os.environ['UZENET_BOOT_ESTIMATE_BYTES_PER_SECOND'] = bad
            assert estimate_tiles(80_000_000, 1000000) == tiles('+~?  ')
        os.environ.pop('UZENET_BOOT_ESTIMATE_BYTES_PER_SECOND')
        with sqlite3.connect(database) as db:
            db.execute('UPDATE official_roms SET file_size=80000001')
        assert status_tiles(checksums[0], 1000000) == bytes(5), 'changed file must clear hint'
        (root/'42.uze').write_bytes(images[1])
        with sqlite3.connect(database) as db:
            db.execute('UPDATE official_roms SET file_size=?', (len(images[1]),))
        with sqlite3.connect(database) as db:
            db.execute('UPDATE official_roms SET published=0')
        assert not available(checksums[0])
        with sqlite3.connect(database) as db:
            db.execute('UPDATE official_roms SET published=1')
            db.execute('INSERT INTO official_roms(id,build,published) VALUES(2,99,1)')
            db.execute('INSERT INTO official_rom_releases VALUES(2,?,?,?,?)',
                       ('OTHERROM', 1, '41.uze', len(images[0])))
        assert not available(checksums[0]), 'ambiguous CRC must not mark either ROM'
        with sqlite3.connect(database) as db:
            db.execute('DELETE FROM official_roms WHERE id=2')
        (root/'41.uze').unlink()
        assert not available(checksums[0]), 'missing history is unknown'
    print('PASS: release-history hints; complete-file ETA, pacing cap, configured rate, units/overflow, changed file, read-only lookup')


if __name__ == '__main__':
    main()
