#!/usr/bin/env python3
from pathlib import Path
import hashlib,json,subprocess,tempfile,zlib,argparse
parser=argparse.ArgumentParser();parser.add_argument('--game',action='store_true');parser.add_argument('--elf',type=Path);parser.add_argument('--spi-banks',type=int);args=parser.parse_args()
root=Path(__file__).resolve().parents[1];build=root/('game-default' if args.game else 'default');name='DIGDUG-arcade-game' if args.game else 'DIGDUG-arcade-prototype'
if args.elf:build=args.elf.resolve().parent;name=args.elf.stem
with tempfile.TemporaryDirectory() as t:
    binaries=[]
    for ext in ('elf','hex'):
        output=Path(t)/(ext+'.bin')
        subprocess.run(['avr-objcopy']+(['-I','ihex'] if ext=='hex' else [])+
                       ['-O','binary','-R','.eeprom',str(build/f'{name}.{ext}'),str(output)],check=True)
        binaries.append(output.read_bytes())
packed=(build/f'{name}.uze').read_bytes()
assert packed[:6]==b'UZEBOX' and binaries[0]==binaries[1]==packed[512:]
if args.spi_banks is not None:
    assert packed[0x199]==args.spi_banks,(packed[0x199],args.spi_banks)
    print(f'SPI RAM header hint: PASS ({args.spi_banks} banks of 64 KiB)')
assert len(binaries[0])<=61440
print(f'Arcade release: PASS ({len(binaries[0])} identical ELF/HEX/UZE application bytes, CRC32 {zlib.crc32(binaries[0]):08x})')
