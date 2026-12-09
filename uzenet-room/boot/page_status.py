"""Match an executable CRC against retained official release history.

Only an unambiguous known older release produces UPDATE AVAILABLE. Ordinary
queries are read-only. Explicit Update & Play requests claim a device-bound
job immediately, so a lost connection cannot defer it until a later boot.
"""
import os
from pathlib import Path
import sqlite3
import stat
import struct
import json
import sys


def resolve_update(checksum):
    database = Path(os.environ.get('UZENET_DB_PATH', '/var/lib/uzenet/accounts.db'))
    with sqlite3.connect(database.resolve().as_uri() + '?mode=ro', uri=True) as db:
        if not db.execute("SELECT 1 FROM sqlite_master WHERE name='official_rom_releases'").fetchone():
            return None
        rows = db.execute('SELECT r.room_rom_id,r.build,r.stored_name,r.file_size,o.build '
                          'FROM official_rom_releases r JOIN official_roms o ON o.id=r.rom_id '
                          'WHERE o.published=1').fetchall()
    directory = os.open(os.environ.get('UZENET_ROM_DIR', '/var/lib/uzenet/roms'),
                        os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
    matches = set()
    try:
        for rom_id, build, stored, size, latest in rows:
            if (not isinstance(stored, str) or not stored or stored.startswith('.') or
                    '/' in stored or '\\' in stored):
                continue
            try:
                fd = os.open(stored, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK, dir_fd=directory)
                with os.fdopen(fd, 'rb') as source:
                    info = os.fstat(source.fileno())
                    if not stat.S_ISREG(info.st_mode) or info.st_size != size:
                        continue
                    header = source.read(512)
                if (len(header) == 512 and header[:6] == b'UZEBOX' and header[7] == 0 and
                        int.from_bytes(header[0x14e:0x152], 'little') == checksum):
                    matches.add((rom_id, build, latest))
            except OSError:
                continue
    finally:
        os.close(directory)
    if (matches and len({(row[0], row[2]) for row in matches}) == 1 and
            all(1 <= build < latest <= 0xffffffff for _, build, latest in matches)):
        rom_id, _, latest = next(iter(matches))
        return rom_id, latest
    return None


def available(checksum):
    return resolve_update(checksum) is not None


def estimate_tiles(size, pacing):
    """Five font indices; effective SD-install rate is server policy, not baud."""
    try:
        effective = int(os.environ.get('UZENET_BOOT_ESTIMATE_BYTES_PER_SECOND', '50000'))
        if not 1 <= effective <= 0xffffffff or not 1 <= pacing <= 0xffffffff:
            raise ValueError('invalid estimate rate')
    except ValueError:
        label = '+~?  '
    else:
        # Include complete-file SD records (LBA + run flags + 512 data + SD CRC) and allow
        # one second for final programming, using the reported BL5 SD-flash
        # time as a provisional assumption. Effective rate includes receiver/
        # CRC/SD overhead. Setup, network and card stalls can take longer.
        wire_bytes = ((size + 511) // 512) * 519
        rate = min(effective, pacing)
        seconds = (wire_bytes + rate - 1) // rate + 1
        label = '+>99d'
        if seconds < 60:
            label = f'+~{seconds:2d}s'
        else:
            for unit, scale in (('m', 60), ('h', 3600), ('d', 86400)):
                count = (seconds + scale - 1) // scale
                if count <= 99:
                    label = f'+~{count:2d}{unit}'
                    break
    return bytes(ord(c)-32 for c in label)


def status_tiles(checksum, pacing=800):
    target = resolve_update(checksum)
    if target is None:
        return bytes(5)
    database = Path(os.environ.get('UZENET_DB_PATH', '/var/lib/uzenet/accounts.db'))
    with sqlite3.connect(database.resolve().as_uri() + '?mode=ro', uri=True) as db:
        row = db.execute('SELECT stored_name,file_size FROM official_roms '
                         'WHERE room_rom_id=? AND build=? AND published=1', target).fetchone()
    if row is None:
        return bytes(5)  # Release changed during lookup; poll again later.
    stored, size = row
    maximum = int(os.environ.get('UZENET_BOOT_MAX_BYTES', 256 * 1024 * 1024))
    if (not isinstance(stored, str) or not stored or stored.startswith('.') or
            '/' in stored or '\\' in stored or not isinstance(size, int) or
            not 512 <= size <= maximum):
        return bytes(5)
    directory = os.open(os.environ.get('UZENET_ROM_DIR', '/var/lib/uzenet/roms'),
                        os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
    try:
        fd = os.open(stored, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK, dir_fd=directory)
        with os.fdopen(fd, 'rb') as source:
            info = os.fstat(source.fileno())
            if not stat.S_ISREG(info.st_mode) or info.st_size != size:
                return bytes(5)
            header = source.read(512)
        if (len(header) != 512 or header[:6] != b'UZEBOX' or header[7] != 0):
            return bytes(5)
    finally:
        os.close(directory)
    # Full hash/executable/dependency validation still occurs on explicit Update.
    return estimate_tiles(size, pacing)


def prepare_update(checksum, user, certificate):
    from request_install import request_install, QUEUED
    target = resolve_update(checksum)
    if target is None:
        return 0
    status, _ = request_install(user, certificate, *target, source_crc=checksum)
    if status != QUEUED:
        return 0
    job = Path(os.environ.get('UZENET_BOOT_ROOT', '/var/lib/uzenet/boot')) / str(user) / certificate.lower() / 'active'
    marker = json.loads((job / 'request').read_text())
    if (marker.get('source_crc32') != checksum or
            (marker.get('rom_id'), marker.get('build')) != target):
        return 0
    return job.stat().st_ino


def main():
    if len(sys.argv) == 4:
        try:
            inode = prepare_update(int(sys.argv[1]), int(sys.argv[2]), sys.argv[3])
        except (OSError, ValueError, sqlite3.Error):
            inode = 0
        sys.stdout.buffer.write(struct.pack('<Q', inode))
        return
    try:
        tiles = status_tiles(int(sys.argv[1]), int(sys.argv[2]))
    except (OSError, ValueError, sqlite3.Error):
        tiles = bytes(5)  # No positive hint on lookup failure.
    sys.stdout.buffer.write(tiles)


if __name__ == '__main__':
    main()
