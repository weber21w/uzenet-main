#!/usr/bin/env python3
"""Pass349: GUI font is pre-expanded in persistent SPI RAM, not child flash."""
from pathlib import Path
from PIL import Image
import re

R=Path(__file__).resolve().parents[1]
bundle=(R/'bundle.h').read_text()
boot=(R/'bootfs.c').read_text()
pv=(R/'previewstream.c').read_text()
pvh=(R/'previewstream.h').read_text()
main=(R/'main.c').read_text()
legacy=(R/'MegaBomber.c').read_text()
builder=(R/'tools/build_uze_bundle.py').read_text()
setup_builder=(R/'tools/build_setup_template.py').read_text()
setup=(R/'data/SETUP.DAT').read_bytes()
font=Image.open(R/'data/graphics/font.png').convert('RGB')

assert font.size==(16,128)
assert len(setup)==660+32*64==2708
assert '#define MB_BUNDLE_SETUP_SECTORS       6U' in bundle
assert '#define MB_BUNDLE_FONT_GLYPHS          32U' in bundle
assert '#define MB_BUNDLE_FONT_TILE_BYTES      64U' in bundle
assert '#define MB_BUNDLE_FONT_SPI_BASE' in bundle
assert '#define FONT_SPI_BASE MB_BUNDLE_FONT_SPI_BASE' in pvh
assert 'SETUP_SLOT = 6 * SECTOR' in builder
assert 'SETUP_BYTES = 30 * 22 + 32 * 64' in builder
assert '#define MB_FS_STATE_ADDR 0xD000U' in boot
assert 'data/graphics/font.inc' not in main
assert 'data/graphics/font.inc' not in legacy
assert 'FontTiles' not in pv
assert 'void RamifyFont(int startoff,u8 numchars)' in pv
assert 'FontSpiRead(FONT_SPI_BASE,ram_tiles,(u16)numchars*FONT_TILE_BYTES);' in pv
assert 'FONT_SPI_BASE+((u32)src*FONT_TILE_BYTES)' in pv
assert 'PreviewGlyphMatches' not in pv
assert 'build_setup()+build_font(font_path)' in setup_builder

# Reconstruct the 32 8x8 source tiles in the same two-column order and verify
# the SETUP payload contains their direct 0/255 pixel representation exactly.
want=bytearray()
for ti in range(32):
    tx=(ti&1)*8; ty=(ti>>1)*8
    for y in range(8):
        for x in range(8):
            rgb=font.getpixel((tx+x,ty+y))
            assert rgb in ((0,0,0),(255,255,255)), rgb
            want.append(0xff if rgb==(255,255,255) else 0x00)
assert setup[660:660+2048]==bytes(want)

# Common cache includes the original music sequences; FAT state follows it.
asset_end=(72+29*5+5+6)*512
fs_state=(1<<16)+0xD000
resume=(1<<16)+0xFFDD
assert asset_end==0x1C800
assert fs_state==0x1D000 and asset_end<fs_state<resume<0x20000

print('PASS: 32 GUI glyphs are stored as 2048 pre-expanded SPI bytes in SETUP.DAT')
print('PASS: gameplay ROMs no longer link FontTiles[] or run the 1bpp pixel expander')
print('PASS: six-sector setup/font cache ends at 0x1C800; FAT cursor lies safely at 0x1D000')
