#!/usr/bin/env python3
from __future__ import annotations

import argparse
from pathlib import Path
import struct

MAGIC = 0xF1F1
HEADER = struct.Struct('<HHI')
ITEM_HEADER = struct.Struct('<BBH')
TYPE_CA = 0x01
TYPE_CERT = 0x02
TYPE_KEY = 0x03
TYPE_NAMES = {TYPE_CA: 'ca', TYPE_CERT: 'cert', TYPE_KEY: 'key'}
TYPE_VALUES = {v: k for k, v in TYPE_NAMES.items()}
MAX_PARTITION_BYTES = 8192


class PkiError(ValueError):
    pass


def _pad4(payload: bytes) -> bytes:
    return payload + b'\xff' * ((-len(payload)) & 3)


def pack_items(items: list[tuple[int | str, int, bytes]]) -> bytes:
    encoded: list[bytes] = []
    for kind, item_id, payload in items:
        if isinstance(kind, str):
            try:
                kind = TYPE_VALUES[kind]
            except KeyError as exc:
                raise PkiError(f'unsupported PKI type: {kind}') from exc
        if kind not in TYPE_NAMES or not (0 <= int(item_id) <= 255):
            raise PkiError('invalid PKI item type/id')
        payload = bytes(payload)
        if not payload or len(payload) > 0xffff:
            raise PkiError('invalid PKI payload length')
        encoded.append(ITEM_HEADER.pack(int(kind), int(item_id), len(payload)) + _pad4(payload))
    if not encoded:
        raise PkiError('empty PKI image')
    body = b''.join(encoded)
    blob = HEADER.pack(MAGIC, len(encoded), len(body)) + body
    if len(blob) > MAX_PARTITION_BYTES:
        raise PkiError(f'PKI image exceeds ESP-AT 8 KiB partition ({len(blob)} bytes)')
    return blob


def parse_items(blob: bytes) -> list[tuple[int, int, bytes]]:
    blob = bytes(blob)
    if len(blob) < HEADER.size:
        raise PkiError('truncated PKI image')
    magic, count, body_len = HEADER.unpack_from(blob)
    if magic != MAGIC or count == 0 or body_len != len(blob) - HEADER.size:
        raise PkiError('invalid ESP-AT PKI header')
    offset = HEADER.size
    out: list[tuple[int, int, bytes]] = []
    for _ in range(count):
        if len(blob) - offset < ITEM_HEADER.size:
            raise PkiError('truncated ESP-AT PKI item')
        kind, item_id, length = ITEM_HEADER.unpack_from(blob, offset)
        offset += ITEM_HEADER.size
        if kind not in TYPE_NAMES or length == 0 or length > len(blob) - offset:
            raise PkiError('invalid ESP-AT PKI item')
        payload = blob[offset:offset + length]
        offset += length
        pad = (-length) & 3
        if len(blob) - offset < pad or any(value != 0xff for value in blob[offset:offset + pad]):
            raise PkiError('invalid ESP-AT PKI padding')
        offset += pad
        out.append((kind, item_id, payload))
    if offset != len(blob):
        raise PkiError('trailing ESP-AT PKI bytes')
    return out


def pack_ca_image(*certificates: bytes) -> bytes:
    return pack_items([(TYPE_CA, index, cert) for index, cert in enumerate(certificates)])


def pack_cert_image(certificate: bytes) -> bytes:
    return pack_items([(TYPE_CERT, 0, certificate)])


def pack_key_image(private_key: bytes) -> bytes:
    return pack_items([(TYPE_KEY, 0, private_key)])


def require_image(blob: bytes, kind: int, *, count: int = 1) -> list[bytes]:
    items = parse_items(blob)
    if len(items) != count or any(item_kind != kind or item_id != index for index, (item_kind, item_id, _) in enumerate(items)):
        raise PkiError('unexpected ESP-AT PKI image contents')
    return [payload for _, _, payload in items]


def main() -> int:
    parser = argparse.ArgumentParser(description='Generate or inspect ESP-AT v2.3 PKI partition images')
    sub = parser.add_subparsers(dest='command', required=True)
    ca = sub.add_parser('ca', help='build a client_ca PKI image')
    ca.add_argument('-o', '--output', required=True)
    ca.add_argument('certificates', nargs='+')
    inspect = sub.add_parser('inspect', help='inspect a PKI image')
    inspect.add_argument('path')
    args = parser.parse_args()
    if args.command == 'ca':
        Path(args.output).write_bytes(pack_ca_image(*(Path(p).read_bytes() for p in args.certificates)))
        return 0
    data = Path(args.path).read_bytes()
    for kind, item_id, payload in parse_items(data):
        print(f'{TYPE_NAMES[kind]} {item_id} {len(payload)}')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
