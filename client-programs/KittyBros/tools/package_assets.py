"""Prepare and verify the single padded UZE with its concatenated asset payload."""
import argparse
from pathlib import Path
import struct
import zlib

ROOT = Path(__file__).resolve().parents[1]
ASSETS = ('tiles', 'kitty_logo', 'kitty_tile_map', 'kitty_palette', 'cat_sprites',
          'cat_meow', 'cat_chirp', 'cat_yowl')
p = argparse.ArgumentParser(description=__doc__)
p.add_argument('output', type=Path)
p.add_argument('--verify', action='store_true')
a = p.parse_args()
output = a.output.resolve()
payload_path = output / 'KittyBros.assets.bin'
if a.verify:
    rom = (output / 'KittyBros.uze').read_bytes()
    payload = payload_path.read_bytes()
    program_size = struct.unpack_from('<I', rom, 8)[0]
    assert rom[:6] == b'UZEBOX' and 0 < program_size <= 61440
    assert struct.unpack_from('<I', rom, 0x195)[0] == len(payload)
    assert len(rom) == 512 + 61440 + len(payload)
    assert rom[512 + program_size:512 + 61440] == b'\xff' * (61440 - program_size)
    assert rom[512 + 61440:] == payload
    assert struct.unpack_from('<I', rom, 0x14e)[0] == zlib.crc32(rom[512:512 + program_size])
    print(f'PASS: single padded UZE, {program_size} program bytes, {len(payload)} appended asset bytes')
else:
    # Read ELF32 symbol/section tables directly, for both Linux and Windows builds.
    elf = (output / 'KittyBros.elf').read_bytes()
    assert elf[:6] == b'\x7fELF\x01\x01'
    section_at = struct.unpack_from('<I', elf, 32)[0]
    section_size, section_count = struct.unpack_from('<HH', elf, 46)
    sections = [struct.unpack_from('<10I', elf, section_at + i * section_size)
                for i in range(section_count)]
    assets = {}
    for section in sections:
        if section[1] != 2:  # SHT_SYMTAB
            continue
        strings = sections[section[6]]
        names = elf[strings[4]:strings[4] + strings[5]]
        for offset in range(section[4], section[4] + section[5], section[9]):
            name_at, address, size, _, _, index = struct.unpack_from('<IIIBBH', elf, offset)
            name = names[name_at:names.find(b'\0', name_at)].decode()
            if name in ASSETS:
                source = sections[index]
                start = source[4] + address - source[3]
                assert size and address + size <= 61440
                assets[name] = elf[start:start + size]
    assert set(assets) == set(ASSETS), set(ASSETS) - set(assets)
    payload_path.write_bytes(b''.join(assets[name] for name in ASSETS))
    properties = (ROOT / 'gameinfo.properties').read_text()
    (output / 'KittyBros.properties').write_text(
        properties.rstrip() + '\ndependency=' + payload_path.as_posix() + '\n')
