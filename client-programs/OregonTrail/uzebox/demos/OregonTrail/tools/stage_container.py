#!/usr/bin/env python3
"""Sector-aligned embedded UZE images and a checksummed directory footer.

The resulting bytes are an intermediate packrom dependency, never a separate
runtime file. Existing asset bytes may precede the stage images unchanged.
"""
from pathlib import Path
import argparse
import hashlib
import json
import struct
import zlib

DEPENDENCY_START = 61952
SECTOR = 512


def fnv(data):
    result = 0x811c9dc5
    for value in data:
        result = ((result ^ value) * 0x01000193) & 0xffffffff
    return result


def validate_image(image, outer=False):
    if len(image) < 512 or image[:8] != b'UZEBOX\x01\x00':
        raise ValueError('invalid ATmega644 UZE header')
    size = struct.unpack_from('<I', image, 8)[0]
    if not 0 < size <= 61440 or len(image) < 512 + size:
        raise ValueError('invalid program size')
    crc = struct.unpack_from('<I', image, 0x14e)[0]
    if zlib.crc32(image[512:512+size]) != crc:
        raise ValueError('program CRC mismatch')
    if not outer and (len(image) != 512+size or struct.unpack_from('<I', image, 0x195)[0]):
        raise ValueError('embedded stages must use shared outer assets, without their own dependency')
    return size


def build_dependency(base, stages):
    if not 1 <= len(stages) <= 30:
        raise ValueError('one to thirty stages required')
    payload = bytearray(base)
    entries = []
    seen = set()
    for ident, image in stages:
        if not 1 <= ident <= 255 or ident in seen:
            raise ValueError('stage IDs must be unique and in 1..255')
        seen.add(ident)
        validate_image(image)
        payload += b'\xff' * (-len(payload) % SECTOR)
        offset = DEPENDENCY_START + len(payload)
        entries.append(dict(id=ident, offset=offset, length=len(image), fnv32=fnv(image),
                            sha256=hashlib.sha256(image).hexdigest()))
        payload += image
    payload += b'\xff' * (-len(payload) % SECTOR)
    footer = bytearray(b'\xff' * SECTOR)
    footer[:16] = struct.pack('<4sBBBBII', b'OTST', 1, 16, len(entries), 0,
                              len(payload) + SECTOR, 0)
    for index, entry in enumerate(entries):
        struct.pack_into('<B3xIII', footer, 16+index*16, entry['id'], entry['offset'],
                         entry['length'], entry['fnv32'])
    struct.pack_into('<I', footer, 12, fnv(footer))
    return bytes(payload + footer), entries


def verify_release(image):
    validate_image(image, outer=True)
    dependency = struct.unpack_from('<I', image, 0x195)[0]
    if dependency < SECTOR or dependency % SECTOR or len(image) != DEPENDENCY_START + dependency:
        raise ValueError('invalid outer dependency size/alignment')
    size = struct.unpack_from('<I', image, 8)[0]
    if image[512+size:DEPENDENCY_START] != b'\xff' * (61440-size):
        raise ValueError('invalid outer program padding')
    footer = bytearray(image[-SECTOR:])
    magic, version, width, count, flags, length, stored = struct.unpack_from('<4sBBBBII', footer)
    if (magic, version, width, flags, length) != (b'OTST', 1, 16, 0, dependency) or not 1 <= count <= 30:
        raise ValueError('invalid stage directory')
    footer[12:16] = b'\x00'*4
    if fnv(footer) != stored:
        raise ValueError('stage directory checksum mismatch')
    seen = set()
    spans = []
    for index in range(count):
        ident, offset, length, checksum = struct.unpack_from('<B3xIII', footer, 16+index*16)
        if any(footer[17+index*16:20+index*16]):
            raise ValueError('unsupported stage entry flags')
        if not ident or ident in seen or offset % SECTOR or offset < DEPENDENCY_START or length <= 512 or offset+length > len(image)-SECTOR:
            raise ValueError('invalid stage bounds/ID')
        seen.add(ident)
        stage = image[offset:offset+length]
        validate_image(stage)
        if fnv(stage) != checksum:
            raise ValueError('stage image checksum mismatch')
        spans.append((offset, offset+length))
    spans.sort()
    if any(left[1] > right[0] for left, right in zip(spans, spans[1:])):
        raise ValueError('overlapping stages')
    return count


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--base', type=Path)
    parser.add_argument('--stage', action='append', default=[], help='ID=intermediate.uze')
    parser.add_argument('--output', type=Path)
    parser.add_argument('--verify', type=Path)
    args = parser.parse_args()
    if args.verify:
        print(f'Embedded stage release: PASS ({verify_release(args.verify.read_bytes())} stages)')
    else:
        if not args.output:
            parser.error('--output is required when building')
        stages = [(int(spec.split('=', 1)[0]), Path(spec.split('=', 1)[1]).read_bytes()) for spec in args.stage]
        dependency, entries = build_dependency(args.base.read_bytes() if args.base else b'', stages)
        args.output.write_bytes(dependency)
        args.output.with_suffix('.json').write_text(json.dumps(dict(total_bytes=len(dependency), stages=entries), indent=2)+'\n')
        print(f'Embedded stage dependency: {len(dependency)} bytes, {len(entries)} stages')


if __name__ == '__main__':
    main()
