#!/usr/bin/env python3
"""Pass 268: hand-authored previews + cross-bank fixed preview cache."""
from pathlib import Path
from PIL import Image
import re

R=Path(__file__).resolve().parents[1]
RAM=36
SLOT=2560
META=16
BASE=0x2000
COUNT=29
TROPHY_SECTORS=5
SECTOR=512
EXPECTED_FIRST9=[10,20,16,12,24,30,22,16,12]


def tile_count(path: Path) -> int:
    im=Image.open(path).convert('RGB')
    assert im.size==(112,112),(path,im.size)
    raw=list(im.getdata())
    tiles=set()
    for ty in range(14):
        for tx in range(14):
            tile=[]
            for yy in range(8):
                row=(ty*8+yy)*112+tx*8
                tile.extend(raw[row:row+8])
            tiles.add(tuple(tile))
    return len(tiles)

counts=[tile_count(R/'data'/'previews'/f'preview{i}.png') for i in range(9)]
assert counts==EXPECTED_FIRST9,counts

# The ordinary pack rule guarantees 26 art tiles. preview5 is intentionally
# exact rather than reduced: SANDMAN has only five distinct drawable glyphs.
assert RAM-10==26
assert counts[5]+len(set('SANDMAN'))==35 <= RAM
for i,c in enumerate(counts):
    packed=8+c*64+14*14
    assert packed <= SLOT-META,(i,c,packed)

h=(R/'previewstream.h').read_text()
b=(R/'bundle.h').read_text()
boot=(R/'bootfs.c').read_text()
pv=(R/'previewstream.c').read_text()
mk=(R/'default'/'Makefile').read_text()

assert '#define PREVIEW_UI_TILES 10' in h
assert '#define PREVIEW_SPI_SLOT_SIZE 2560UL' in h
assert '#define MB_BUNDLE_PREVIEW_SECTORS     5U' in b
assert '--max-tiles 31 --slot-size 2560' in mk
assert 'static void PreviewSpiRead(u32 addr' in pv
assert 'SpiRamReadInto((u8)(addr>>16),off,d,n);' in pv
assert 'PreviewNameGlyphCount(name)' in pv
assert 'vram+((u16)(y+yy)*VRAM_TILES_H)+x' in pv
assert '#define MB_FS_STATE_BANK 1U' in boot
assert '#define MB_FS_STATE_ADDR 0x6000U' in boot
assert 'u32 dst=0;' in boot
assert 'SpiRamWriteFrom((u8)(dst>>16),(u16)dst,ram_tiles,MB_BUNDLE_SECTOR_BYTES);' in boot
assert 'if(spi_banks<2U)' in boot

TROPHY_BASE=BASE+COUNT*SLOT
SETUP_SECTORS=6
ASSET_END=TROPHY_BASE+(TROPHY_SECTORS+SETUP_SECTORS)*SECTOR
FS_STATE=(1<<16)+0x6000
RESUME=(1<<16)+0xFFDD
assert TROPHY_BASE==0x14200
assert ASSET_END==0x15800
assert FS_STATE==0x16000 and FS_STATE>ASSET_END
assert ASSET_END < RESUME < 0x20000

cross=[]
for i in range(COUNT):
    lo=BASE+i*SLOT
    hi=lo+SLOT-1
    if lo<0x10000<=hi:
        cross.append(i)
assert cross==[22],cross

print('PASS: manual preview0..8 exact tile counts:',counts)
print('PASS: preview5 remains exact at 30 art tiles; SANDMAN adds 5 glyphs = 35/36 RAM tiles')
print('PASS: fixed preview slots are 2560 bytes; preview22 crosses 0xffff/0x10000 and loader is 24-bit')
print('PASS: common asset cache is 0x00000..0x157ff, FAT state begins at 0x16000, resume mailbox remains below 0x20000')
print('PASS: two 64K SPI banks (128 KiB) remain sufficient for the base/MIDI common cache')
