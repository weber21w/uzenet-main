#!/usr/bin/env python3
import pathlib
import hashlib
import json
from unittest.mock import patch
import struct
import tempfile
import unittest
import zlib

from package_uze import generate, ROOT, FLASH_LIMIT, PAYLOAD_OFFSET, verify_hex, verify_uze


def record(address, payload):
    data = bytes([len(payload)]) + address.to_bytes(2, 'big') + b'\0' + payload
    return ':' + (data + bytes([-sum(data) & 255])).hex() + '\n'


class Packaging(unittest.TestCase):
    def test_crossplay_rejects_changed_profile(self):
        with tempfile.TemporaryDirectory() as folder:
            with self.assertRaises(ValueError):
                generate(pathlib.Path(folder), 'changed-simulation-flags')

    def test_crossplay_rejects_changed_core(self):
        with tempfile.TemporaryDirectory() as folder:
            root=pathlib.Path(folder)
            (root/'core.c').write_bytes(b'changed physics')
            (root/'shared-core.json').write_text(json.dumps(dict(
                profile='production',compat='0x0a3f1f64',
                sources={'core.c':hashlib.sha256(b'original physics').hexdigest()})))
            with patch('package_uze.ROOT',root):
                with self.assertRaisesRegex(ValueError,'Shared gameplay source changed'):
                    generate(root/'out','production')

    def test_bootloader_boundary(self):
        with tempfile.TemporaryDirectory() as folder:
            path = pathlib.Path(folder) / 'game.hex'
            path.write_text(record(FLASH_LIMIT-1, b'x'))
            verify_hex(path)
            path.write_text(record(FLASH_LIMIT, b'x'))
            with self.assertRaises(ValueError):
                verify_hex(path)

    def test_padded_dependency_and_crc(self):
        with tempfile.TemporaryDirectory() as folder:
            root = pathlib.Path(folder)
            payload = root / 'data.bin'
            payload.write_bytes(b'embedded')
            data = bytearray(PAYLOAD_OFFSET + 8)
            data[:6] = b'UZEBOX'
            struct.pack_into('<I', data, 8, 1)
            struct.pack_into('<I', data, 334, zlib.crc32(b'x'))
            struct.pack_into('<I', data, 0x195, 8)
            data[512] = ord('x')
            data[513:PAYLOAD_OFFSET] = b'\xff' * (PAYLOAD_OFFSET-513)
            data[PAYLOAD_OFFSET:] = b'embedded'
            path = root / 'game.uze'
            path.write_bytes(data)
            verify_uze(path, payload)
            for position in (512, 513, PAYLOAD_OFFSET):
                bad = data.copy()
                bad[position] ^= 1
                path.write_bytes(bad)
                with self.assertRaises(ValueError):
                    verify_uze(path, payload)


if __name__ == '__main__':
    unittest.main()
