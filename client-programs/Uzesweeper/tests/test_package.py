#!/usr/bin/env python3
"""Verify the deployable UZE's CRC, padding and concatenated binary assets."""
from pathlib import Path
import struct
import zlib

ROOT=Path(__file__).resolve().parents[1]
rom=(ROOT/'default/uzesweeper.uze').read_bytes()
assert rom[:6]==b'UZEBOX'
program_size=struct.unpack_from('<I',rom,8)[0]
assert 0<program_size<=61440
assert zlib.crc32(rom[512:512+program_size])==struct.unpack_from('<I',rom,334)[0]
assert rom[512+program_size:61952]==b'\xff'*(61440-program_size)
length=struct.unpack_from('<I',rom,0x195)[0]
payload=rom[61952:]
assert length==len(payload)>0
assert payload==(ROOT/'default/uzesweeper.assets').read_bytes()
assert payload[:8]==b'UZSWAS01'
count=struct.unpack_from('<H',payload,8)[0]
assert count==9
end=10+24*count
names=[]
for i in range(count):
    name,offset,size=struct.unpack_from('<16sII',payload,10+24*i)
    names.append(name.rstrip(b'\0').decode())
    assert offset==end and size>0
    end+=size
assert end==len(payload)
assert names==['GameTiles','TitleTiles','GameSprites','waves']+[f'Song{i}' for i in range(1,6)]
print(f'PASS: one padded UZE, {program_size} program bytes, {length} appended asset bytes')
