#!/usr/bin/env python3
"""Build and render palette-accurate Uze8Ball Mode 13 previews.

The generated PNGs use the exact 15-entry BBGGGRRR palette, background tiles,
ROM sprite banks, VRAM layout and sprite descriptors used by the game. They are
host previews rather than emulator captures, but no colors or art are invented.
"""
from __future__ import annotations

import ctypes
import pathlib
import re
import subprocess
import sys
from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parents[1]
BUILD = ROOT / "tools" / "preview_build"
SO = BUILD / "libuze8ball_preview.so"
OUT = ROOT / "docs" / "previews"

W_TILES = 24
H_TILES = 17
W = W_TILES * 8
H = H_TILES * 8
MAX_SPRITES = 24
TILE_BASE = 128
TRANSPARENT = 15


def load_extended_to_standard() -> list[int]:
    """Build the exact inverse pair map generated from kernel paletteTable.h."""
    text = (ROOT / "mode13_pair_encoding.h").read_text(encoding="utf-8")
    table = [0] * 256
    seen = set()
    for a, b, encoded in re.findall(
        r"POOL_M13_PAIR_(\d+)_(\d+)\s+0x([0-9A-Fa-f]{2})", text
    ):
        ai, bi, ei = int(a), int(b), int(encoded, 16)
        table[ei] = ai | (bi << 4)
        seen.add(ei)
    if len(seen) != 225:
        raise RuntimeError(f"expected 225 extended pair encodings, found {len(seen)}")
    return table


EXTENDED_TO_STANDARD = load_extended_to_standard()

BTN_Y = 0x0004
BTN_SELECT = 0x0008
BTN_START = 0x0010

SOURCES = [
    "billiards_game.c", "uze_billiards.c", "pool_table.c",
    "pool_math_tables.c", "pool_ball_frames.c", "pool_ball_palette.c",
    "mode13_renderer.c", "mode13_ball_assets.c", "mode13_palette.c",
    "tools/preview_host_runtime.c",
]

DEFS = [
    "-Dmain=uze_game_main", "-DPOOL_HOST_PREVIEW=1",
    "-DVIDEO_MODE=13", "-DINTRO_LOGO=0", "-DSCROLLING=0",
    "-DVRAM_TILES_H=24", "-DSCREEN_TILES_V=17", "-DFIRST_RENDER_LINE=60",
    "-DEXTENDED_PALETTE=1", "-DRAM_TILES_COUNT=16", "-DMAX_SPRITES=24",
    "-DPHYSICS_MAX_SUBSTEPS=2", "-DPOOL_COMPACT_MODE13=1",
    "-DPOOL_ROM_ONLY_BALL_RENDERER=1", "-DPOOL_USE_INTERNAL_STRIPE_ATLAS=0",
    "-DPOOL_BALL_AZ_FRAMES=8", "-DPOOL_BALL_TILT_FRAMES=4",
    "-DPOOL_MODE13_NATIVE_PACKING=1", "-DPOOL_TILE_BASE=128",
    "-DPOOL_NO_AUDIO=1", "-DPOOL_RAM_TILE_BUDGET=16",
    "-DPOOL_AIM_TILE_RESERVE=2", "-DPOOL_SHOW_RENDER_STATS=0",
    "-DPOOL_DRAW_CUE_STICK=1",
    "-DPOOL_LOW_FLICKER_BALLS=1",
    "-DPOOL_CPU_PLAYER=1", "-DPOOL_CPU_BANK_SHOTS=1",
    "-DPOOL_CPU_COMBO_SHOTS=1",
]


def build() -> None:
    BUILD.mkdir(parents=True, exist_ok=True)
    cmd = [
        "cc", "-shared", "-fPIC", "-O2", "-std=gnu99",
        "-I", str(ROOT / "tools" / "host_stub"), "-I", str(ROOT),
        *DEFS, *[str(ROOT / src) for src in SOURCES], "-o", str(SO),
    ]
    subprocess.run(cmd, check=True)


def bbgggrrr(value: int) -> tuple[int, int, int]:
    r = value & 7
    g = (value >> 3) & 7
    b = (value >> 6) & 3
    return round(r * 255 / 7), round(g * 255 / 7), round(b * 255 / 3)


class Sprite(ctypes.Structure):
    _fields_ = [("x", ctypes.c_uint8), ("y", ctypes.c_uint8),
                ("tileIndex", ctypes.c_uint8), ("flags", ctypes.c_uint8)]


def array(lib, ctype, name: str, count: int):
    return (ctype * count).in_dll(lib, name)


def decode_tile(tile_bytes, tile_index: int, palette, transparent=None, extended=False):
    base = tile_index * 32
    pixels = [[0] * 8 for _ in range(8)]
    for y in range(8):
        for pair in range(4):
            value = tile_bytes[base + y * 4 + pair]
            if extended:
                value = EXTENDED_TO_STANDARD[value]
            values = (value & 0x0F, value >> 4)
            for sub, idx in enumerate(values):
                pixels[y][pair * 2 + sub] = None if idx == transparent else palette[idx]
    return pixels


def render(lib, filename: str) -> None:
    palette_raw = array(lib, ctypes.c_uint8, "PoolMode13Palette", 15)
    palette = [bbgggrrr(v) for v in palette_raw] + [(0, 0, 0)]
    vram = array(lib, ctypes.c_uint8, "vram", 32 * 32)
    bg = array(lib, ctypes.c_uint8, "PoolTableTiles", 32 * (35 + 18 + 36))
    banks = [
        array(lib, ctypes.c_uint8, "PoolBallBank0", 32 * 128),
        array(lib, ctypes.c_uint8, "PoolBallBank1", 32 * 96),
        array(lib, ctypes.c_uint8, "PoolBallBank2", 32 * 132),
        array(lib, ctypes.c_uint8, "PoolBallBank3", 32 * 137),
    ]
    sprites = array(lib, Sprite, "sprites", MAX_SPRITES)

    img = Image.new("RGB", (W, H), palette[1])
    px = img.load()
    for ty in range(H_TILES):
        for tx in range(W_TILES):
            raw = vram[ty * W_TILES + tx]
            tile = raw - TILE_BASE if raw >= TILE_BASE else raw
            tile_pixels = decode_tile(bg, tile, palette, extended=True)
            for y in range(8):
                for x in range(8):
                    px[tx * 8 + x, ty * 8 + y] = tile_pixels[y][x]

    for spr in sprites:
        if spr.x >= W or spr.y >= H:
            continue
        bank = (spr.flags >> 6) & 3
        tile_pixels = decode_tile(banks[bank], spr.tileIndex, palette, TRANSPARENT)
        for y in range(8):
            yy = spr.y + y
            if yy >= H:
                continue
            for x in range(8):
                xx = spr.x + x
                if xx >= W:
                    continue
                color = tile_pixels[y][x]
                if color is not None:
                    px[xx, yy] = color

    OUT.mkdir(parents=True, exist_ok=True)
    img.resize((W * 4, H * 4), Image.Resampling.NEAREST).save(OUT / filename)



def render_palette(lib) -> None:
    palette_raw = array(lib, ctypes.c_uint8, "PoolMode13Palette", 15)
    palette = [bbgggrrr(v) for v in palette_raw]
    cell = 32
    img = Image.new("RGB", (15 * cell, cell), (0, 0, 0))
    px = img.load()
    for i, color in enumerate(palette):
        for y in range(cell):
            for x in range(i * cell, (i + 1) * cell):
                px[x, y] = color
    OUT.mkdir(parents=True, exist_ok=True)
    img.save(OUT / "palette_actual_mode13.png")

def tick(lib, joy_var, value: int) -> None:
    joy_var.value = value
    lib.GameTick()


def release(lib, joy_var) -> None:
    tick(lib, joy_var, 0)


def main() -> int:
    build()
    lib = ctypes.CDLL(str(SO))
    lib.GameInit.restype = None
    lib.GameTick.restype = None
    lib.PoolPreview_SetCpuTurn.restype = None
    lib.PoolPreview_SetCpuBankTurn.restype = None
    lib.PoolPreview_SetCpuComboTurn.restype = None
    joy = ctypes.c_uint16.in_dll(lib, "host_joypad")
    render_palette(lib)

    lib.GameInit()
    release(lib, joy)
    render(lib, "title_actual_mode13.png")

    tick(lib, joy, BTN_START)
    release(lib, joy)
    tick(lib, joy, BTN_Y)       # place cue ball
    release(lib, joy)
    render(lib, "aim_actual_mode13.png")

    # The pocket-art preview is the exact 24x12-tile table region from the
    # gameplay frame, retained at the same 4x nearest-neighbor scale.
    aim=Image.open(OUT / "aim_actual_mode13.png")
    aim.crop((0, 4 * 32, 4 * W, 4 * 128)).save(OUT / "pockets_actual_mode13.png")
    aim.crop((4 * 132, 4 * 52, 4 * 184, 4 * 108)).save(OUT / "rack_actual_mode13.png")

    tick(lib, joy, BTN_SELECT)  # English selector
    release(lib, joy)
    render(lib, "english_actual_mode13.png")

    # Re-enter aiming and advance to the contact frame of the visible stroke.
    lib.GameInit()
    release(lib, joy)
    tick(lib, joy, BTN_START)
    release(lib, joy)
    tick(lib, joy, BTN_Y)
    release(lib, joy)
    tick(lib, joy, BTN_Y)       # begin shot animation
    release(lib, joy)
    for _ in range(5):
        release(lib, joy)
    render(lib, "strike_actual_mode13.png")

    # Advance through cue contact and several live physics updates. This frame
    # exercises the tile-aligned one-RAM-tile ball renderer rather than the
    # static pre-break background patch.
    for _ in range(14):
        release(lib, joy)
    render(lib, "break_low_flicker_actual_mode13.png")

    lib.PoolPreview_SetCpuTurn()
    release(lib, joy)
    render(lib, "cpu_actual_mode13.png")

    lib.PoolPreview_SetCpuBankTurn()
    release(lib, joy)
    render(lib, "cpu_bank_actual_mode13.png")

    lib.PoolPreview_SetCpuComboTurn()
    release(lib, joy)
    render(lib, "cpu_combo_actual_mode13.png")

    print(f"Wrote previews to {OUT}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
