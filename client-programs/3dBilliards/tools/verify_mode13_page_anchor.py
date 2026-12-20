#!/usr/bin/env python3
"""Verify the stock-linker Mode 13 page anchor without an AVR toolchain."""
from __future__ import annotations
import os
import pathlib
import shutil
import subprocess
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
CC = shutil.which("cc") or shutil.which("gcc")
LD = shutil.which("ld")
NM = shutil.which("nm")
OBJDUMP = shutil.which("objdump")
if not all((CC, LD, NM, OBJDUMP)):
    raise SystemExit("host C/binutils tools are required")

common = [
    "-std=gnu99", "-O2", f"-I{ROOT / 'tools/host_stub'}", f"-I{ROOT}",
    "-DVIDEO_MODE=13", "-DSCROLLING=0", "-DVRAM_TILES_H=24",
    "-DSCREEN_TILES_H=24", "-DSCREEN_TILES_V=17", "-DVRAM_TILES_V=17",
    "-DMAX_SPRITES=24", "-DRAM_TILES_COUNT=16",
    "-DPOOL_COMPACT_MODE13=1", "-DPOOL_MODE13_NATIVE_PACKING=1",
    "-DPOOL_TILE_BASE=128",
]
with tempfile.TemporaryDirectory(prefix="uze8ball_page_") as td:
    out = pathlib.Path(td)
    subprocess.run([CC, *common, "-c", str(ROOT / "pool_table.c"),
                    "-o", str(out / "pool_table.o")], check=True)
    subprocess.run([CC, "-c", str(ROOT / "mode13_page_anchor.S"),
                    "-o", str(out / "anchor.o")], check=True)
    sections = subprocess.check_output([OBJDUMP, "-h", str(out / "pool_table.o")], text=True)
    if ".uze_progmem_origin" not in sections:
        raise SystemExit("PoolTableTiles is not in .uze_progmem_origin")
    (out / "link.ld").write_text(
        "SECTIONS { .text 0 : { . = 0x8c; KEEP(*(.uze_progmem_origin)) } "
        "/DISCARD/ : { *(*) } }\n"
    )
    subprocess.run([LD, "-T", str(out / "link.ld"), str(out / "anchor.o"),
                    str(out / "pool_table.o"), "-o", str(out / "test.elf")], check=True)
    symbols = subprocess.check_output([NM, "-n", str(out / "test.elf")], text=True)
    found = {}
    for line in symbols.splitlines():
        fields = line.split()
        if len(fields) >= 3 and fields[2] in {"PoolMode13PageAnchor", "PoolTableTiles"}:
            found[fields[2]] = int(fields[0], 16)
    if found.get("PoolMode13PageAnchor") != 0x100 or found.get("PoolTableTiles") != 0x100:
        raise SystemExit(f"page anchor simulation failed: {found}")
print("Mode 13 page-anchor placement verified: PoolTableTiles @ 0x0100")
