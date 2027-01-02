#!/usr/bin/env python3
"""pack.py game.bin game.uze: add the Uzebox ROM header (SPI RAM and ESP8266 needed)."""
import struct, sys, zlib
code = open(sys.argv[1], 'rb').read()
assert len(code) <= 61440, len(code)
h = bytearray(512)
h[:8] = b'UZEBOX\x01\x00'
struct.pack_into('<IH', h, 8, len(code), 2026)
h[14:20] = b'Mesh3D'
from pathlib import Path as _P
_icp = _P(__file__).resolve().parent / 'icon.raw'
if _icp.exists():
    _ic = _icp.read_bytes()
    h[78:334] = bytes(((_ic[i*3]&0xE0)>>5)|((_ic[i*3+1]&0xE0)>>2)|(_ic[i*3+2]&0xC0) for i in range(256))
struct.pack_into('<I', h, 334, zlib.crc32(code))
h[0x152], h[0x193], h[0x199] = 0x33, 0x30, 2
open(sys.argv[2], 'wb').write(h + code)
