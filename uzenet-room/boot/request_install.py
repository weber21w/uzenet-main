#!/usr/bin/env python3
"""Resolve an exact published ROM build and queue it for one authenticated device.

Room supplies the UID and certificate fingerprint; the AVR supplies only ID/build.
No network or SD access occurs here. All filesystem paths come from server state.
"""
import hashlib
import json
import os
from pathlib import Path
import re
import sqlite3
import stat
import sys
import tempfile
import zlib

# Source checkout and installed helper directory both contain queue_boot.py.
sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
from queue_boot import queue

QUEUED, MISSING, CHANGED, BUSY, INVALID, DENIED, ERROR = range(7)


def request_install(user, certificate, rom_id, build, check=False, *, source_crc=None):
    if not re.fullmatch(r'[A-Za-z0-9_-]{8}', rom_id) or not (0 if check else 1) <= build <= 0xffffffff:
        return INVALID, 0
    database = Path(os.environ.get('UZENET_DB_PATH', '/var/lib/uzenet/accounts.db'))
    rom_dir = Path(os.environ.get('UZENET_ROM_DIR', '/var/lib/uzenet/roms'))
    root = Path(os.environ.get('UZENET_BOOT_ROOT', '/var/lib/uzenet/boot'))
    with sqlite3.connect(database.resolve().as_uri() + '?mode=ro', uri=True) as db:
        row = db.execute('SELECT build,file_name,stored_name,file_size,sha256 FROM official_roms '
                         'WHERE room_rom_id=? AND published=1', (rom_id,)).fetchone()
        checksum = None
        # Preserve the sidecar's optional imported ROM inventory as well. Raw
        # companion files remain CATALOG/GET items, not executable updates.
        if row is None and db.execute("SELECT 1 FROM sqlite_master WHERE type='table' AND name='rom_files'").fetchone():
            imported = db.execute('SELECT build,file_name,stored_name,file_size,crc32 FROM rom_files WHERE id=?',
                                  (rom_id,)).fetchone()
            if imported is not None and str(imported[1]).lower().endswith('.uze'):
                row, checksum = (*imported[:4], None), imported[4]
    if row is None:
        return MISSING, 0
    latest, filename, stored, size, digest = row
    if not isinstance(latest, int) or not 1 <= latest <= 0xffffffff:
        return INVALID, 0
    if not check and latest != build:
        return CHANGED, latest
    if (not isinstance(stored, str) or not stored or stored.startswith('.') or
            '/' in stored or '\\' in stored or not isinstance(filename, str) or
            not filename.lower().endswith('.uze')):
        return INVALID, latest
    maximum = int(os.environ.get('UZENET_BOOT_MAX_BYTES', 256 * 1024 * 1024))
    if not isinstance(size, int) or not 512 <= size <= maximum:
        return INVALID, latest
    parent = os.open(rom_dir, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
    try:
        fd = os.open(stored, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK, dir_fd=parent)
    finally:
        os.close(parent)
    with os.fdopen(fd, 'rb') as source:
        info = os.fstat(source.fileno())
        if not stat.S_ISREG(info.st_mode) or info.st_size != size:
            return INVALID, latest
        data = source.read(size + 1)
    actual = hashlib.sha256(data).hexdigest()
    valid_hash = (isinstance(digest, str) and actual == digest.lower()) if checksum is None else (
        isinstance(checksum, int) and zlib.crc32(data) == checksum)
    if len(data) != size or not valid_hash:
        return INVALID, latest
    if check:
        # Same C/status/build contract as the existing ROM sidecar, but Room
        # returns it only to the requesting connection, not every device of a UID.
        from unfs_fat import validate_rom
        validate_rom(data)
        return (1 if build == latest else 2 if build < latest else 3), latest
    identity = dict(rom_id=rom_id, build=build, sha256=actual, filename=filename)
    if source_crc is not None:
        if not isinstance(source_crc, int) or not 0 <= source_crc <= 0xffffffff:
            return INVALID, latest
        identity['source_crc32'] = source_crc
    marker = json.dumps(identity, sort_keys=True).encode()
    # Snapshot the exact bytes validated above. The queue must never reopen a
    # release path which an administrator could replace between check and copy.
    with tempfile.TemporaryDirectory(prefix='uzenet-release-') as temporary:
        source = Path(temporary) / 'snapshot.uze'
        source.write_bytes(data)
        try:
            queue(root, user, certificate, source, mode='p', filename=filename,
                  request=marker, archive_completed=True, activate=source_crc is not None)
        except BlockingIOError:
            return BUSY, latest
        except ValueError as error:
            return (BUSY if 'job already exists' in str(error) else INVALID), latest
    return QUEUED, latest


def main():
    try:
        user, certificate, rom_id, build, command = sys.argv[1:]
        status, latest = request_install(int(user), certificate, rom_id, int(build), check=command == '1')
    except (OSError, ValueError, sqlite3.Error):
        status, latest = ERROR, 0
    sys.stdout.buffer.write(bytes([status]) + latest.to_bytes(4, 'little'))
    sys.stdout.buffer.flush()


if __name__ == '__main__':
    main()
