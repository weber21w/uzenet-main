#!/usr/bin/env python3
"""Verify padded UZE packaging, metadata, CRC and exact appended assets."""
import argparse
from pathlib import Path
import struct
import zlib
from make_assets import build
from uzenet_rom_metadata import load
ROOT=Path(__file__).resolve().parents[1]
MAGIC=b'UZROMID1'

def check_identity(program,metadata):
    assert program.count(MAGIC)==1, 'browser must contain one canonical release marker'
    offset=program.index(MAGIC)
    assert offset+20<=len(program), 'truncated 20-byte release identity'
    expected=MAGIC+metadata['room_rom_id'].encode('ascii')+metadata['build'].to_bytes(4,'little')
    assert program[offset:offset+20]==expected, 'release Room ID/build does not match official-rom.json'
    return {'room_rom_id':metadata['room_rom_id'],'build':metadata['build'],'marker_offset':offset}

def check(path,metadata=None):
    metadata=load(ROOT/'official-rom.json') if metadata is None else metadata
    raw=path.read_bytes()
    assert raw[:6]==b'UZEBOX', 'missing UZE header'
    size=struct.unpack_from('<I',raw,8)[0]
    dependency=struct.unpack_from('<I',raw,0x195)[0]
    assert 0<size<=61440, 'program overlaps bootloader'
    identity=check_identity(raw[512:512+size],metadata)
    assert len(raw)==61952+dependency, 'bundle not padded or truncated'
    assert raw[512+size:61952]==b'\xff'*(61440-size), 'incorrect ROM padding'
    assert struct.unpack_from('<I',raw,0x14e)[0]==zlib.crc32(raw[512:512+size]), 'program CRC mismatch'
    assert raw[0x199]==2, '128 KiB SPI RAM hint missing'
    assert raw[0x152]&32 and raw[0x193]&32, 'ESP support/default missing'
    assert raw[0x19c]&4, 'area-weighted video hint missing'
    assert raw[61952:]==build(), 'missing or changed concatenated asset payload'
    print(f"PASS: {path.name}: {identity['room_rom_id']} build {identity['build']}, canonical 20-byte identity, single padded UZE, {size} program bytes, {dependency} bundled asset bytes")
    return identity
if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('rom',type=Path)
    check(parser.parse_args().rom)
