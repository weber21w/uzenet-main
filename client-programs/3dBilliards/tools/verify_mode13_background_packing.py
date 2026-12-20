#!/usr/bin/env python3
"""Verify every background-tile byte uses Mode 13 extended pair encoding."""
from __future__ import annotations

import ctypes
import pathlib
import re
import subprocess

ROOT = pathlib.Path(__file__).resolve().parents[1]
BUILD = ROOT / "tools" / "packing_verify_build"
TILE_BYTES = 32 * (35 + 18 + 36)
SOURCES = [
    "billiards_game.c", "uze_billiards.c", "pool_table.c",
    "pool_math_tables.c", "pool_ball_frames.c", "pool_ball_palette.c",
    "mode13_renderer.c", "mode13_ball_assets.c", "mode13_palette.c",
    "pool_audio.c", "tools/preview_host_runtime.c",
]
BASE_DEFS = [
    "-Dmain=uze_game_main", "-DPOOL_HOST_PREVIEW=1", "-DVIDEO_MODE=13",
    "-DINTRO_LOGO=0", "-DSCROLLING=0", "-DVRAM_TILES_H=24",
    "-DSCREEN_TILES_V=17", "-DFIRST_RENDER_LINE=60",
    "-DEXTENDED_PALETTE=1", "-DRAM_TILES_COUNT=16", "-DMAX_SPRITES=24",
    "-DPHYSICS_MAX_SUBSTEPS=2", "-DPOOL_COMPACT_MODE13=1",
    "-DPOOL_ROM_ONLY_BALL_RENDERER=1", "-DPOOL_USE_INTERNAL_STRIPE_ATLAS=0",
    "-DPOOL_BALL_AZ_FRAMES=8", "-DPOOL_BALL_TILT_FRAMES=4",
    "-DPOOL_TILE_BASE=128", "-DPOOL_NO_AUDIO=1",
    "-DPOOL_RAM_TILE_BUDGET=16", "-DPOOL_AIM_TILE_RESERVE=2",
    "-DPOOL_SHOW_RENDER_STATS=0", "-DPOOL_DRAW_CUE_STICK=1",
    "-DPOOL_CPU_PLAYER=0", "-DPOOL_CPU_BANK_SHOTS=0",
    "-DPOOL_CPU_COMBO_SHOTS=0",
]


def pair_table() -> list[int]:
    text = (ROOT / "mode13_pair_encoding.h").read_text(encoding="utf-8")
    result = [0] * 256
    count = 0
    for a, b, enc in re.findall(
        r"POOL_M13_PAIR_(\d+)_(\d+)\s+0x([0-9A-Fa-f]{2})", text
    ):
        result[int(a) | (int(b) << 4)] = int(enc, 16)
        count += 1
    if count != 225:
        raise SystemExit(f"expected 225 pair definitions, found {count}")
    return result


def build(native: int) -> pathlib.Path:
    BUILD.mkdir(parents=True, exist_ok=True)
    output = BUILD / f"tiles_{native}.so"
    cmd = [
        "cc", "-shared", "-fPIC", "-O0", "-std=gnu99",
        "-I", str(ROOT / "tools" / "host_stub"), "-I", str(ROOT),
        *BASE_DEFS, f"-DPOOL_MODE13_NATIVE_PACKING={native}",
        *[str(ROOT / source) for source in SOURCES], "-o", str(output),
    ]
    subprocess.run(cmd, check=True)
    return output


def read_tiles(path: pathlib.Path) -> bytes:
    lib = ctypes.CDLL(str(path))
    array_type = ctypes.c_uint8 * TILE_BYTES
    return bytes(array_type.in_dll(lib, "PoolTableTiles"))


def main() -> int:
    standard = read_tiles(build(0))
    encoded = read_tiles(build(1))
    table = pair_table()
    for offset, (src, got) in enumerate(zip(standard, encoded)):
        expected = table[src]
        if got != expected:
            tile, within = divmod(offset, 32)
            raise SystemExit(
                f"background packing mismatch at tile {tile}, byte {within}: "
                f"standard 0x{src:02x}, expected 0x{expected:02x}, got 0x{got:02x}"
            )
    print(f"Mode 13 background packing verified: {len(encoded)} bytes converted exactly")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
