#!/usr/bin/env python3
"""One padded UZE; keep the release manifest in its appended dependency payload."""
from pathlib import Path
import hashlib
import json
import struct
import sys
import zlib
root=Path(__file__).resolve().parents[1]
build=root/'build'
if sys.argv[1]=='payload':
    meta=json.loads((root/'official-rom.json').read_text())
    meta['assets_sha256']=hashlib.sha256((root/'data.inc').read_bytes()).hexdigest()
    (build/'assets.dat').write_bytes(b'MGDATA1\0'+json.dumps(meta,sort_keys=True).encode()+b'\n')
else:
    rom=(build/'MINIGOLF.UZE').read_bytes()
    payload=(build/'assets.dat').read_bytes()
    size=struct.unpack_from('<I',rom,8)[0]
    assert rom[:6]==b'UZEBOX' and size<=61440
    assert len(rom)==61952+len(payload) and rom[61952:]==payload
    assert struct.unpack_from('<I',rom,405)[0]==len(payload)
    assert zlib.crc32(rom[512:512+size])==struct.unpack_from('<I',rom,334)[0]
    assert rom[512:61952].count(b'UZROMID1MINIGLF1')==1
    marker=rom.index(b'UZROMID1MINIGLF1',512,61952)
    assert struct.unpack_from('<I',rom,marker+16)[0]==json.loads((root/'official-rom.json').read_text())['build']
    print('Verified padded, self-contained MINIGOLF.UZE:',len(rom),'bytes; SHA-256',hashlib.sha256(rom).hexdigest())
