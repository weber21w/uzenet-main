#!/usr/bin/env python3
"""Render the paused emulator's VRAM, restore records, RAM pixels and palette."""
from pathlib import Path
import json
import struct
import zlib
from validate_graphics_contract import asm_symbol_values
from mode13_sprite_atlas import EXTENDED_TO_STANDARD

root = Path(__file__).resolve().parents[1]
snapshot = json.loads((root/'default/frame1600-sram.json').read_text(encoding='utf-8-sig'))
memory = snapshot['values']
symbols = {name: value-0x800000 for name,value in snapshot['symbols'].items()}
assert len(memory) == 4096
vram = list(memory[0x900:0xc0c])
count = memory[symbols['free_tile_index']]
assert count <= 54
for tile in range(count):
    record = symbols['ram_tiles_restore']+3*tile
    address = memory[record] | memory[record+1]<<8
    assert 0x900 <= address < 0xc0c
    vram[address-0x900] = tile
rom = asm_symbol_values(root/'data/graphics/generated_assets.S','game_tiles')
rows = []
for y in range(208):
    row = bytearray([0])
    for x in range(240):
        tile = vram[(y//8)*30+x//8]
        offset = (tile & 127)*32+(y%8)*4+(x%8)//2
        code = rom[offset] if tile & 128 else memory[0x100+offset]
        color = memory[0x800+code+(x & 1)]
        row.extend(((color & 7)*255//7, ((color>>3)&7)*255//7, (color>>6)*255//3))
    rows.append(row)
def chunk(name,data):
    return struct.pack('>I',len(data))+name+data+struct.pack('>I',zlib.crc32(name+data)&0xffffffff)
png = b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',240,208,8,2,0,0,0))
png += chunk(b'IDAT',zlib.compress(b''.join(rows)))+chunk(b'IEND',b'')
(root/'default/memory-render.png').write_bytes(png)
print(f'Rendered {count} RAM tiles over captured VRAM')
