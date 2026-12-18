#!/usr/bin/env python3
"""Generate alias-free RGB background conversion data from original CHR."""
from hashlib import sha256
import json
from pathlib import Path

from generate_ram13 import generate as generate_packed
from nes_colors import NES_REFERENCE_RGB
from rom import ROOT, Rom, chr_pixels, source_rom, write_if_changed
from title_assets import dac


def generate():
    generate_packed()
    rom = Rom.read(source_rom())
    packed = (ROOT/'data/ram13/chr-packed2.bin').read_bytes()
    pixels = chr_pixels(rom.chr)
    assert len(packed) == 8192
    for tile in range(512):
        assert bytes((packed[tile*16+y*2+x//4] >> ((x % 4)*2)) & 3
                     for y in range(8) for x in range(8)) == pixels[tile]
    out = ROOT/'data/rgb-background'
    write_if_changed(out/'dac.bin', bytes(dac(rgb) for rgb in NES_REFERENCE_RGB))
    write_if_changed(out/'opacity4.bin', bytes(sum(8 >> x for x in range(4)
                     if (value >> (2*x)) & 3) for value in range(256)))
    write_if_changed(out/'deplane.bin', bytes(
        sum(((value >> (2*x)) & 1) << (7-x) for x in range(4)) |
        sum(((value >> (2*x+1)) & 1) << (3-x) for x in range(4))
        for value in range(256)))
    write_if_changed(out/'reverse8.bin', bytes(int(f'{v:08b}'[::-1],2) for v in range(256)))
    inputs = ('tools/generate_rgb_background.py','tools/generate_ram13.py',
              'tools/nes_colors.py','tools/title_assets.py','tools/rom.py',
              'data/ram13/chr-packed2.bin')
    report = dict(rom_sha256=rom.digest,
        source_chr_rom_file_offset=16+32768, source_chr_bytes=8192,
        packed_chr_bytes=8192, source_chr_bytes_per_tile=16,
        palette_bytes=128, palette_groups=4, palette_pairs_per_group=16,
        universal_colour_zero_only_alias=True, fixed_visible_colour_aliases=False,
        sources={p:sha256((ROOT/p).read_bytes()).hexdigest() for p in inputs},
        outputs={p:sha256((out/p).read_bytes()).hexdigest() for p in
                 ('dac.bin','opacity4.bin','deplane.bin','reverse8.bin')})
    write_if_changed(out/'manifest.json',json.dumps(report,indent=2)+'\n')
    return report


if __name__ == '__main__':
    generate()
