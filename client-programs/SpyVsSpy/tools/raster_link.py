#!/usr/bin/env python3
"""Derive a fixed-address raster linker layout from this checkout's kernel."""
import argparse
import re
from pathlib import Path
from rom import ROOT, write_if_changed

parser = argparse.ArgumentParser()
parser.add_argument("--kernel", type=Path, required=True)
parser.add_argument("--stream", action="store_true")
args = parser.parse_args()
source = (args.kernel / "uzebox_linkscript.x").read_text()
marker = "    *(.progmem*)"
assert source.count(marker) == 1, "Kernel linker layout changed; inspect before patching"
source = source if args.stream else source.replace(marker, marker + '''
    ASSERT(. <= 0x1000, "Pre-tile constants overlap fixed ROM tile bank");
    . = 0x1000;
    KEEP(*(.spy_rom_tiles))
    ASSERT(. == 0x2000, "Native raster needs exactly 128 fixed ROM tiles");
    KEEP(*(.spy_menu_tiles))
    ASSERT(. == 0x2000 || . == 0x3000, "Optional menu bank must be exactly 4 KiB");
    KEEP(*(.spy_chr_source))
''')
source, regions = re.subn(r'data\s+\(rw!x\)\s*:\s*ORIGIN = 0x800060, LENGTH = 0xffa0',
                         'data (rw!x) : ORIGIN = 0x800100, LENGTH = 0x1000', source)
assert regions == 1, "Inspect changed kernel SRAM region before linking"
marker = '  .bss   : AT (ADDR (.bss))'
assert source.count(marker) == 1
source = source.replace(marker, '  .bss 0x800d00 : AT (ADDR (.bss))')
write_if_changed(ROOT / ("data/stream-raster.ld" if args.stream else "data/native-raster.ld"), source)
