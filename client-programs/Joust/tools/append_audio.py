"""Append the sound pack using packrom's standard UZE dependency layout."""
import argparse,struct,zlib
from pathlib import Path
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('rom',type=Path);p.add_argument('pack',type=Path);a=p.parse_args()
rom=bytearray(a.rom.read_bytes());pack=a.pack.read_bytes()
assert rom[:6]==b'UZEBOX' and len(rom)>=512
size=struct.unpack_from('<I',rom,8)[0]
assert 0<size<=61440 and len(rom)>=512+size
assert pack[:8] in (b'JOUST4\0\2',b'JOUST4\0\3')
assert len(pack)==struct.unpack_from('<I',pack,12)[0]<=131072
assert zlib.crc32(pack[32:])==struct.unpack_from('<I',pack,16)[0]
rom=rom[:512+size]
# The dependency includes the sound image, alignment and writable score sectors.
save_offset=(61952+len(pack)+511)&~511
struct.pack_into('<I',rom,0x195,save_offset+4*512-61952)
rom.extend(b'\xff'*(61952-len(rom)))
rom.extend(pack)
rom.extend(b'\xff'*(save_offset-len(rom)))
# One independently writable sector per difficulty; CRC detects damaged tables.
def crc16(data):
 crc=0
 for v in data:
  crc ^= v<<8
  for _ in range(8):crc=((crc<<1)^0x1021 if crc&0x8000 else crc<<1)&65535
 return crc
for difficulty in range(4):
 payload=bytes(30)
 sector=b'JOUSTHS'+bytes([difficulty])+payload+struct.pack('<H',crc16(payload))
 rom.extend(sector+b'\xff'*(512-len(sector)))
a.rom.write_bytes(rom)
print(f'Packed single-file {a.rom}: {len(rom)} bytes, audio at 61952, four score sectors at {save_offset}')
