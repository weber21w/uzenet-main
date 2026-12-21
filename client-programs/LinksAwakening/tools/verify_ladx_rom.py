"""Check the local reference ROM and locate the prototype's source assets in it.

Matching a byte sequence verifies content, not which table the game selects at
runtime. No ROM bytes are copied to the report or distributed asset pack.
"""
import argparse
import hashlib
import json
import struct
from pathlib import Path

from export_ladx import ROOT, SRC, OUT, ROOMS, block, bytes_in, png_tiles, rgb_values
from PIL import Image
from ladx_rooms import physics_table, room_stream, assembly_bytes, section

ENGLISH_10 = '07c211479386825042efb4ad31bb525f'


def planar(name, sprite=False):
    tiles = png_tiles(name, sprite)
    if sprite:
        width = Image.open(SRC / 'gfx' / name).width // 8
        # The disassembly's OAM converter emits vertical 8x16 tile pairs.
        tiles = [tiles[row + x + dy] for row in range(0, len(tiles), width*2)
                 for x in range(width) for dy in (0, width)]
    output = bytearray()
    for tile in tiles:
        for y in range(8):
            for bit in range(2):
                output.append(sum(((tile[y*8+x] >> bit) & 1) << (7-x)
                                  for x in range(8)))
    return bytes(output)


def colors(text, count):
    return b''.join(struct.pack('<H', (r//8) | ((g//8)<<5) | ((b//8)<<10))
                    for r, g, b in rgb_values(text)[:count])


def verify(path):
    rom = path.read_bytes()
    if len(rom) < 0x150:
        raise ValueError('ROM is too short to contain a Game Boy header')
    md5 = hashlib.md5(rom).hexdigest()
    header_sum = 0
    for value in rom[0x134:0x14d]:
        header_sum = (header_sum-value-1) & 255
    global_sum = (sum(rom)-sum(rom[0x14e:0x150])) & 65535
    report = dict(md5=md5, sha256=hashlib.sha256(rom).hexdigest(), bytes=len(rom),
                  revision='English DX 1.0' if md5 == ENGLISH_10 else 'unsupported',
                  title=rom[0x134:0x143].rstrip(b'\0').decode('ascii', errors='replace'),
                  cgb_flag=rom[0x143], sgb_flag=rom[0x146], cartridge_type=rom[0x147],
                  version=rom[0x14c], header_checksum_ok=header_sum == rom[0x14d],
                  global_checksum_ok=global_sum == int.from_bytes(rom[0x14e:0x150], 'big'),
                  assets=[])
    assets = {}
    for name in ('world/ow_mabe_village.cgb.png', 'world/overworld_landscape.cgb.png',
                 'world/overworld_1.cgb.png', 'world/animated_tiles.w32.cgb.png',
                 'characters/oam_link_2.cgb.png'):
        assets['gfx/' + name] = planar(name, name.startswith('characters/'))
    assets['overworld object tilemap'] = bytes(bytes_in((SRC / 'data/objects_tilemaps/overworld.cgb.asm').read_text()))
    assets['OverworldObjectsAttrmap_01'] = bytes(bytes_in(block('data/object_attributes/overworld_a.asm', 'OverworldObjectsAttrmap_01')))
    for room in ROOMS:
        label = f'RoomGBCOverlay{room:02X}'
        assets[label] = bytes(bytes_in(block('data/rooms_gbc_overlays/overworld_a.asm', label)))
    palette = (SRC / 'data/palettes/overworld.asm').read_text().split('OverworldPalette03::')[1].split('OverworldPalette04::')[0]
    assets['OverworldPalette03 first 8 palettes'] = colors(palette, 32)
    assets['Link default sprite palette'] = colors((SRC / 'data/palettes/default_sprites.asm').read_text(), 4)
    assets['OverworldObjectPhysicFlags'] = physics_table()
    for room in ROOMS:
        assets[f'Overworld{room:02X} physical commands'] = room_stream(room)
    for label in ('SmallHouseObjectOffsets','SmallHouseObjectIds'):
        assets[label] = assembly_bytes(section('code/overworld_macros.asm',label))
    for name, data in assets.items():
        offsets = []
        start = 0
        while data:
            offset = rom.find(data, start)
            if offset < 0:
                break
            offsets.append(offset)
            start = offset + 1
        report['assets'].append(dict(name=name, bytes=len(data), matched=bool(offsets),
                                     offsets=offsets, bank_addresses=[
                                         f'{v//0x4000:02X}:{v%0x4000+(0x4000 if v>=0x4000 else 0):04X}'
                                         for v in offsets]))
    report['passed'] = (md5 == ENGLISH_10 and len(rom) == 1048576
                        and report['header_checksum_ok'] and report['global_checksum_ok']
                        and all(a['matched'] for a in report['assets']))
    OUT.mkdir(parents=True, exist_ok=True)
    (OUT / 'rom-validation.json').write_text(json.dumps(report, indent=2)+'\n')
    return report


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('rom', nargs='?', type=Path, default=ROOT / 'assets/linksawakening.gbc')
    result = verify(parser.parse_args().rom)
    print(json.dumps(result, indent=2))
    raise SystemExit(0 if result['passed'] else 1)
