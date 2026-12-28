#!/usr/bin/env python3
"""Check ELF, direct-load HEX and packaged UZE contain identical application bytes."""
from pathlib import Path
import subprocess,tempfile,zlib
root=Path(__file__).resolve().parents[1]
build=root/'default'
with tempfile.TemporaryDirectory() as folder:
    images=[]
    for extension in ('elf','hex'):
        output=Path(folder)/(extension+'.bin')
        input_format=['-I','ihex'] if extension=='hex' else []
        subprocess.run(['avr-objcopy']+input_format+['-O','binary','-R','.eeprom',str(build/('DIGDUG.'+extension)),str(output)],check=True)
        images.append(output.read_bytes())
packed=(build/'DIGDUG.uze').read_bytes()
assert packed[:6]==b'UZEBOX'
assert images[0]==images[1]==packed[512:],'ELF/HEX/UZE application bytes differ'
assert len(images[0])<=61440,'application overlaps the 4KB bootloader'
print(f'Release images: PASS ({len(images[0]):,} identical application bytes, CRC32 {zlib.crc32(images[0]):08x})')
