#!/usr/bin/env python3
from __future__ import annotations

import argparse
import binascii
import os
import re
import struct
import tempfile
from pathlib import Path

PADDED = 61952
HEADER = 512
MAX_PROGRAM = 61440


def atomic_write(path: Path, data: bytes, mode: int = 0o644) -> None:
    path.parent.mkdir(parents=True, exist_ok=True)
    fd, name = tempfile.mkstemp(prefix=f'.{path.name}.', dir=path.parent)
    try:
        with os.fdopen(fd, 'wb') as f:
            f.write(data)
            f.flush()
            os.fsync(f.fileno())
        os.chmod(name, mode)
        os.replace(name, path)
    except Exception:
        try:
            os.unlink(name)
        except FileNotFoundError:
            pass
        raise


def parse_catalog(path: Path) -> tuple[list[str], dict[str, int]]:
    lines: list[str] = []
    builds: dict[str, int] = {}
    if not path.exists():
        return ['# id\tbuild\tsd_filename\tlabel\timage\tvisibility\tcrc32'], builds
    for line in path.read_text().splitlines():
        lines.append(line)
        if not line or line.startswith('#'):
            continue
        fields = line.split('\t')
        if len(fields) >= 2:
            try:
                builds[fields[0]] = int(fields[1], 10)
            except ValueError:
                pass
    return lines, builds


def main() -> None:
    ap = argparse.ArgumentParser()
    ap.add_argument('rom_id')
    ap.add_argument('build', type=int)
    ap.add_argument('source_uze', type=Path)
    ap.add_argument('sd_filename')
    ap.add_argument('label')
    ap.add_argument('--private', action='store_true')
    ap.add_argument('--force', action='store_true', help='allow replacing the same/newer catalog build')
    ap.add_argument('--root', type=Path, default=Path('/var/lib/uzenet-roms'))
    args = ap.parse_args()

    if not re.fullmatch(r'[A-Za-z0-9_-]{8}', args.rom_id):
        raise SystemExit('ROM ID must be exactly 8 letters/digits/_/-')
    if not 1 <= args.build <= 0xffffffff:
        raise SystemExit('build out of range')
    if not re.fullmatch(r'[A-Za-z0-9_-]{1,8}\.[A-Za-z0-9_-]{1,3}', args.sd_filename):
        raise SystemExit('SD filename must be a simple 8.3 name such as UZESPY.UZE')
    if len(args.label) > 32 or any(ord(c) < 32 or ord(c) > 126 for c in args.label):
        raise SystemExit('label must be <=32 printable ASCII characters')

    data = args.source_uze.read_bytes()
    if len(data) < HEADER or data[:6] != b'UZEBOX':
        raise SystemExit('invalid UZE file')
    program = struct.unpack_from('<I', data, 8)[0]
    if not 1 <= program <= MAX_PROGRAM:
        raise SystemExit('invalid UZE program size')
    minimum = HEADER + program
    if len(data) < minimum:
        raise SystemExit('UZE truncated')
    padded = data[:minimum] + b'\xff' * (PADDED - minimum)
    if len(padded) != PADDED:
        raise SystemExit('source UZE exceeds fixed update slot')

    root = args.root
    images = root / 'images'
    catalog = root / 'catalog.tsv'
    lines, builds = parse_catalog(catalog)
    old_build = builds.get(args.rom_id)
    if old_build is not None and args.build <= old_build and not args.force:
        raise SystemExit(f'refusing build {args.build}: catalog already has {args.rom_id} build {old_build}; use --force to replace')

    crc = binascii.crc32(padded) & 0xffffffff
    image_name = f'{args.rom_id}-b{args.build}.uze'
    atomic_write(images / image_name, padded)

    kept: list[str] = []
    for line in lines:
        if line and not line.startswith('#') and line.split('\t', 1)[0] == args.rom_id:
            continue
        kept.append(line)
    if not kept:
        kept = ['# id\tbuild\tsd_filename\tlabel\timage\tvisibility\tcrc32']
    visibility = 'private' if args.private else 'public'
    kept.append(f'{args.rom_id}\t{args.build}\t{args.sd_filename}\t{args.label}\t{image_name}\t{visibility}\t{crc:08x}')
    atomic_write(catalog, ('\n'.join(kept) + '\n').encode('ascii'))
    print(f'published {args.rom_id} build {args.build}: {images / image_name} crc32={crc:08x} visibility={visibility}')


if __name__ == '__main__':
    main()
