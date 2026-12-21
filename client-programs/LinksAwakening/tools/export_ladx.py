"""Export three Mabe Village DX room previews from source, without a GB ROM.

GBC overlays supply visuals; a separate decoder supplies original physical
objects, collision flags and safe spawns. Preserve attributes for future work.
"""
from collections import Counter
import hashlib
import json
from pathlib import Path
import re
import struct
from PIL import Image
from ladx_rooms import decode, spawn
from spi_tiles import SpiTiles

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / 'disassembly/src'
OUT = ROOT / 'default'
ROOMS = (0xA2, 0xA3, 0xB2)
RECORD_SIZE = 4096

def block(path, label):
    text = (SRC / path).read_text()
    part = text.split(label + '::', 1)[1]
    return re.split(r'^\w+::', part, maxsplit=1, flags=re.M)[0]

def bytes_in(text):
    result = []
    for line in text.splitlines():
        line = line.split(';')[0]
        if re.search(r'\bdb\b', line):
            result.extend(int(v, 16) for v in re.findall(r'\$([0-9a-fA-F]{2})', line))
    return result

def png_tiles(name, sprite=False):
    im = Image.open(SRC / 'gfx' / name).convert('L')
    if im.width % 8 or im.height % 8:
        raise ValueError(name)
    result = []
    for y in range(0, im.height, 8):
        for x in range(0, im.width, 8):
            values = list(im.crop((x, y, x+8, y+8)).getdata())
            if any(v not in (0, 85, 170, 255) for v in values):
                raise ValueError('Unexpected source color: ' + name)
            result.append([v // 85 if sprite else 3-v//85 for v in values])
    return result

def dac(rgb):
    r, g, b = rgb
    return ((r * 7 + 127)//255) | (((g * 7 + 127)//255)<<3) | (((b * 3 + 127)//255)<<6)

def rgb_dac(value):
    return ((value & 7)*255//7, ((value >> 3)&7)*255//7, (value >> 6)*85)

def rgb_values(text):
    return [tuple(bytes.fromhex(v)) for v in re.findall(r'#([0-9A-Fa-f]{6})', text)]

def pack4(values):
    return bytes((values[i]<<4) | values[i+1] for i in range(0, len(values), 2))

def export():
    OUT.mkdir(parents=True, exist_ok=True)
    obj_tiles = bytes_in((SRC / 'data/objects_tilemaps/overworld.cgb.asm').read_text())
    attrs = bytes_in(block('data/object_attributes/overworld_a.asm', 'OverworldObjectsAttrmap_01'))
    assert len(obj_tiles) == len(attrs) == 1024
    # BG signed tile IDs: 00..1F regional, 20..7F landscape, F0..FF base.
    tiles = {i: t for i,t in enumerate(png_tiles('world/ow_mabe_village.cgb.png'))}
    tiles.update({i+0x20:t for i,t in enumerate(png_tiles('world/overworld_landscape.cgb.png'))})
    tiles.update({i+0xF0:t for i,t in enumerate(png_tiles('world/overworld_1.cgb.png')[:16])})
    tiles.update({i+0x6C:t for i,t in enumerate(png_tiles('world/animated_tiles.w32.cgb.png')[32:36])})
    # This palette has a local assembly label inside it; take first 8 rgb rows.
    palette_text = (SRC / 'data/palettes/overworld.asm').read_text().split('OverworldPalette03::')[1].split('OverworldPalette04::')[0]
    palettes = [dac(c) for c in rgb_values(palette_text)[:32]]
    sprite_palette = [dac(c) for c in rgb_values((SRC / 'data/palettes/default_sprites.asm').read_text())[:4]]
    # The first sheet includes equipment/VFX; the second begins with a complete
    # downward-facing 16x16 Link frame.
    link = png_tiles('characters/oam_link_2.cgb.png', sprite=True)
    width = Image.open(SRC / 'gfx/characters/oam_link_2.cgb.png').width // 8
    sprite = [link[i] for i in (0, 1, width, width+1)]
    records, report = [], []
    spi_tiles = SpiTiles()
    blank_reference = spi_tiles.reference([0]*64, 0)
    spi_maps = bytearray()
    spi_attrs = bytearray()
    for room in ROOMS:
        objects = bytes_in(block('data/rooms_gbc_overlays/overworld_a.asm', f'RoomGBCOverlay{room:02X}'))
        assert len(objects) == 80
        colored = [None] * 320
        raw_attrs = [0] * 320
        spi_references = [0] * 320
        for pos, obj in enumerate(objects):
            for q in range(4):
                tile = obj_tiles[obj*4+q]
                attr = attrs[obj*4+q]
                if attr & 8:
                    raise ValueError('Unimplemented VRAM bank 1')
                pixels = tiles[tile]
                flipped = [pixels[(7-y if attr & 0x40 else y)*8 + (7-x if attr & 0x20 else x)] for y in range(8) for x in range(8)]
                idx = (pos//10*2+q//2)*20 + pos%10*2+q%2
                colored[idx] = [palettes[(attr&7)*4+c] for c in flipped]
                raw_attrs[idx] = attr
                spi_references[idx] = spi_tiles.reference(pixels, attr)
        spi_maps.extend(spi_tiles.map_data([blank_reference]*40 + spi_references))
        # Bank and flips are resolved into references; keep palette and priority.
        spi_attrs.extend(bytes([0]*40 + [a & 0x87 for a in raw_attrs]))
        counts = Counter(c for t in colored for c in t)
        # Slot 0 is reserved for sprite transparency; visible black has its own slot.
        pal = list(dict.fromkeys(sprite_palette[1:]))
        pal += [c for c,_ in counts.most_common() if c not in pal]
        pal = pal[:15]
        def index(c):
            rgb = rgb_dac(c)
            return 1 + min(range(len(pal)), key=lambda i: sum((a-b)**2 for a,b in zip(rgb, rgb_dac(pal[i]))))
        palette = bytes([0] + pal + [0]*(15-len(pal)))
        unique = [bytes(32)]  # tile 0 = blank HUD/loading tile
        tilemap = [0]*40
        for t in colored:
            packed = pack4([index(c) for c in t])
            if packed not in unique:
                unique.append(packed)
            tilemap.append(unique.index(packed))
        # Four RAM sprite source tiles follow background tiles; 9 temporary tiles
        # cover an unaligned 16x16 sprite. Fail instead of corrupting SRAM.
        sprite_base = len(unique)
        for t in sprite:
            unique.append(pack4([0 if c == 0 else index(sprite_palette[c]) for c in t]))
        if len(unique) > 51:
            raise ValueError(f'Room {room:02X}: {len(unique)} tiles exceeds 51 resident tiles')
        physical, physics, warps = decode(room)
        start = spawn(physics)
        payload = palette + bytes(tilemap) + b''.join(unique) + bytes(raw_attrs) + bytes(objects)
        payload += physical + physics + bytes(start)
        header = struct.pack('<4sBBBBHH', b'LAR1', 2, room, len(unique), sprite_base, len(payload), sum(payload)&65535)
        record = (header + payload).ljust(RECORD_SIZE, b'\0')
        assert len(record) == RECORD_SIZE
        records.append(record)
        preview = Image.new('RGB', (160,144))
        for y in range(144):
            for x in range(160):
                t = unique[tilemap[(y//8)*20+x//8]]
                v = t[(y%8)*4+(x%8)//2]
                c = (v>>4) if x%2 == 0 else (v&15)
                preview.putpixel((x,y), rgb_dac(palette[c]))
        preview.resize((640,576), Image.Resampling.NEAREST).save(OUT / f'room_{room:02X}.png')
        report.append(dict(room=f'{room:02X}', resident_tiles=len(unique), sprite_base=sprite_base,
                           source_dac_colors=len(counts), palette_colors=len(pal),
                           approximated_dac_colors=sum(c not in pal for c in counts),
                           spawn=list(start), physical_objects=list(physical), physics=list(physics),
                           warps=[list(w) for w in warps],
                           sha256=hashlib.sha256(record).hexdigest()))
    pack = b''.join(records)
    (OUT / 'LADX.DAT').write_bytes(pack)
    # Separate experimental renderer assets; the existing LAR1 firmware still
    # consumes LADX.DAT. Addresses are relative to the tile bank's SPI base.
    spi_data = spi_tiles.data()
    (OUT / 'BG4DIR.BIN').write_bytes(spi_data)
    (OUT / 'BG4MAP.BIN').write_bytes(spi_maps)
    (OUT / 'BG4ATTR.BIN').write_bytes(spi_attrs)
    # Single SD file for loading into SPI RAM at LADX_SPI_BG_BASE. Header is
    # followed by tile records, room maps, room attributes and DAC palettes.
    spi_payload = spi_data + spi_maps + spi_attrs + bytes(palettes)
    spi_header = struct.pack('<4sBBHHHHH', b'BG41', 1, len(ROOMS),
                             len(spi_tiles.tiles), len(spi_data), len(spi_maps),
                             len(spi_attrs), sum(spi_payload) & 65535)
    (OUT / 'LADXBG.DAT').write_bytes(spi_header + spi_payload)
    (OUT / 'spi-tiles.json').write_text(json.dumps(dict(
        version=1, format='chunky-2bpp-four-orientations',
        tile_stride=64, orientation_offsets=[0,16,32,48],
        unique_tiles=len(spi_tiles.tiles), tile_bytes=len(spi_data),
        map_format='little-endian uint16 byte offsets relative to tile bank base',
        map_bytes_per_room=720, attributes_bytes_per_room=360,
        attribute_mask=0x87, palettes=palettes, rooms=[f'{r:02X}' for r in ROOMS],
        sha256=hashlib.sha256(spi_data).hexdigest()), indent=2)+'\n')
    (OUT / 'assets.json').write_text(json.dumps(dict(format='LAR1', version=2, record_size=RECORD_SIZE,
                                                    bytes=len(pack), rooms=report), indent=2)+'\n')
    print(json.dumps(report, indent=2))

if __name__ == '__main__':
    export()
