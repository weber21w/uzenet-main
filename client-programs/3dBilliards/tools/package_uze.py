#!/usr/bin/env python3
"""Generate compatibility metadata and verify the single-file ROM package."""
import argparse
import hashlib
import json
import pathlib
import struct
import zlib

ROOT = pathlib.Path(__file__).resolve().parent.parent
FLASH_LIMIT = 60 * 1024
PAYLOAD_OFFSET = 512 + FLASH_LIMIT


def generate(out, profile):
    digest = hashlib.sha256(profile.encode())
    sources = sorted([*ROOT.glob('*.c'), *ROOT.glob('*.h'),
                      *ROOT.glob('*.inc'), *ROOT.glob('*.S'),
                      *ROOT.glob('network/vendor/*.[ch]')])
    for source in sources:
        digest.update(source.relative_to(ROOT).as_posix().encode() + b'\0')
        digest.update(source.read_bytes())
    fingerprint = digest.digest()
    contract = json.loads((ROOT / 'shared-core.json').read_text())
    if profile != contract['profile'] and profile != 'host-fixture':
        raise ValueError('Crossplay build profile differs from the pinned Uze8Ball baseline')
    for name, expected in contract['sources'].items():
        if hashlib.sha256((ROOT/name).read_bytes()).hexdigest() != expected:
            raise ValueError('Shared gameplay source changed: '+name+'; review crossplay compatibility')
    out.mkdir(parents=True, exist_ok=True)
    (out / 'pool_net_compat.h').write_text(
        '#define POOL_NET_COMPAT 0x' + (f"{int(contract['compat'], 16):08x}" if profile != 'host-fixture' else 'ffffffff') + 'UL\n')
    # Assets live in flash. Append a build manifest through packrom dependency=
    # so even ROM-only profiles retain the padded, one-file distribution format.
    (out / 'uze8ball-data.bin').write_bytes(b'UZE8BALL' + fingerprint)
    metadata = (ROOT / 'gameinfo.properties').read_text()
    (out / 'gameinfo.properties').write_text(
        metadata.rstrip() + '\ndependency=dep/uze8ball-data.bin\n')


def verify_hex(path):
    base = 0
    for line in path.read_text().splitlines():
        record = bytes.fromhex(line.removeprefix(':'))
        if sum(record) & 255 or len(record) != record[0] + 5:
            raise ValueError('invalid Intel HEX record')
        count, address, kind = record[0], int.from_bytes(record[1:3], 'big'), record[3]
        if kind == 0 and count and base + address + count > FLASH_LIMIT:
            raise ValueError('program exceeds the 60 KiB bootloader limit; refusing truncated .uze')
        if kind == 4:
            base = int.from_bytes(record[4:6], 'big') << 16
        if kind == 2:
            base = int.from_bytes(record[4:6], 'big') << 4


def verify_uze(path, payload):
    data, expected = path.read_bytes(), payload.read_bytes()
    if (data[:6] != b'UZEBOX' or len(data) != PAYLOAD_OFFSET + len(expected)
            or struct.unpack_from('<I', data, 0x195)[0] != len(expected)
            or data[PAYLOAD_OFFSET:] != expected):
        raise ValueError('invalid padded .uze or missing embedded payload')
    size = struct.unpack_from('<I', data, 8)[0]
    if (not 0 < size <= FLASH_LIMIT or
            any(value != 255 for value in data[512+size:PAYLOAD_OFFSET]) or
            zlib.crc32(data[512:512+size]) != struct.unpack_from('<I', data, 334)[0]):
        raise ValueError('invalid program size, padding, or ROM checksum')
    print(f'Verified single padded .uze: {len(data)} bytes, embedded payload {len(expected)} bytes')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--generate', type=pathlib.Path)
    parser.add_argument('--profile', default='')
    parser.add_argument('--hex', type=pathlib.Path)
    parser.add_argument('--uze', type=pathlib.Path)
    parser.add_argument('--payload', type=pathlib.Path)
    args = parser.parse_args()
    if args.generate:
        generate(args.generate, args.profile)
    if args.hex:
        verify_hex(args.hex)
    if args.uze:
        verify_uze(args.uze, args.payload)
