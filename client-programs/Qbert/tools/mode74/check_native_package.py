#!/usr/bin/env python3
"""Validate each native experiment as one padded cartridge with its payload."""
from pathlib import Path
import argparse,hashlib,json,struct,zlib
ROOT=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser();p.add_argument('rom');p.add_argument('dependency');a=p.parse_args()
rom=ROOT/'mode74'/a.rom;data=rom.read_bytes();n=struct.unpack_from('<I',data,8)[0];dep=struct.unpack_from('<I',data,405)[0]
end=512+61440+dep
if len(data)==end+1 and data[-1]==255:data=data[:-1];rom.write_bytes(data)
assert data[:6]==b'UZEBOX' and len(data)==end and n<=61440
assert zlib.crc32(data[512:512+n])==struct.unpack_from('<I',data,334)[0]
assert b'UZROMID1QBERTM7N' in data[512:512+n]
assert data[512+n:61952]==b'\xff'*(61440-n)
assert data[61952:]==(ROOT/'mode74'/a.dependency).read_bytes()
assets=(ROOT/'mode74/native-test.bin').read_bytes();assert data[512+0xA000:512+0xA000+len(assets)]==assets
report=dict(result='PASS',bytes=len(data),program_bytes=n,dependency_bytes=dep,sha256=hashlib.sha256(data).hexdigest(),runtime_files=[rom.name],separate_runtime_data_files=[])
(ROOT/'verification'/(rom.stem+'-package.json')).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
