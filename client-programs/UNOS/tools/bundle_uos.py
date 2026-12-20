#!/usr/bin/env python3
from pathlib import Path
import argparse, struct, zlib
ROM_BYTES=512+60*1024
VFS_BYTES=64*1024*1024
ap=argparse.ArgumentParser()
ap.add_argument('--rom',type=Path,required=True)
ap.add_argument('--vfs',type=Path,required=True)
ap.add_argument('--output',type=Path,required=True)
a=ap.parse_args()
rom=bytearray(a.rom.read_bytes())
if len(rom)<512 or rom[:6]!=b'UZEBOX':
    raise SystemExit(f'{a.rom}: invalid UZE header')
program_bytes=struct.unpack_from('<I',rom,8)[0]
if not 0<program_bytes<=60*1024 or len(rom) not in (512+program_bytes,ROM_BYTES):
    raise SystemExit(f'{a.rom}: invalid program/padded record size')
if zlib.crc32(rom[512:512+program_bytes])&0xffffffff != struct.unpack_from('<I',rom,0x14e)[0]:
    raise SystemExit(f'{a.rom}: program CRC mismatch')
# Stock packrom need not understand the old rompad property. Preserve the real
# flash program length/CRC, pad only the outer record, and advertise its attached
# dependency so emulators and Bootloader5 tools can retain the virtual disk.
struct.pack_into('<I',rom,0x195,VFS_BYTES)
# Four-clock monochrome pixels require area-weighted display sampling.
# Preserve this hint even with an older packrom that ignores the property.
rom[0x19c] |= 0x04
rom.extend(b'\xff'*(ROM_BYTES-len(rom)))
if a.vfs.stat().st_size != VFS_BYTES:
    raise SystemExit(f'{a.vfs}: expected VFS size {VFS_BYTES}, got {a.vfs.stat().st_size}')
with a.output.open('wb') as out:
    out.write(rom)
    with a.vfs.open('rb') as f:
        while True:
            b=f.read(1<<20)
            if not b: break
            out.write(b)
print(f'{a.output}: {a.output.stat().st_size} bytes')
print(f'  UZE record: 0..{ROM_BYTES-1} ({ROM_BYTES//512} sectors)')
print(f'  UOSFS:      {ROM_BYTES}..{ROM_BYTES+VFS_BYTES-1}')
