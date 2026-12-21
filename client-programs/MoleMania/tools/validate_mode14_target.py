#!/usr/bin/env python3
"""Static checks for the Mole Mania Mode 14 target configuration."""

from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MAP_SIZE = 20 * 18
REQUIRED_MAPS = {
    "data/screen_assets.inc": (
        "mode_select_map",
        "file_select_map",
        "intro_map",
        "pause_map",
    ),
    "data/first_room_assets.inc": (
        "first_room_above_map",
        "first_room_underground_map",
    ),
    "data/level1_rooms_assets.inc": (
        "level1_room2_above_map",
        "level1_room2_underground_map",
        "level1_room3_above_map",
        "level1_room3_underground_map",
    ),
    "data/room4_assets.inc": ("room4_map", "room4_underground_map"),
    "data/room5_assets.inc": ("room5_map", "room5_underground_map"),
    "data/room6_assets.inc": ("room6_map", "room6_underground_map"),
    "data/room7_assets.inc": ("room7_map", "room7_underground_map"),
    "data/room8_assets.inc": ("room8_map",),
}


def values_for_array(text: str, name: str) -> list[int]:
    pattern = re.compile(
        rf"\b{name}\s*\[\s*\]\s*=\s*\{{(?P<body>.*?)\}}\s*;",
        re.DOTALL,
    )
    match = pattern.search(text)
    if not match:
        raise AssertionError(f"array not found: {name}")
    body = re.sub(r"/\*.*?\*/", "", match.group("body"), flags=re.DOTALL)
    body = re.sub(r"//.*", "", body)
    tokens = re.findall(r"(?<![A-Za-z0-9_])(?:0x[0-9A-Fa-f]+|\d+)", body)
    return [int(token, 0) for token in tokens]


def require(text: str, pattern: str, description: str) -> None:
    if not re.search(pattern, text, re.MULTILINE):
        raise AssertionError(description)


def main() -> None:
    makefile = (ROOT / "default/Makefile.flash").read_text()
    source = (ROOT / "MoleMania.c").read_text()
    mode_def = (ROOT / "videoMode14/videoMode14.def.h").read_text()
    mode_core = (ROOT / "videoMode14/videoMode14core.s").read_text()

    require(makefile, r"-DVIDEO_MODE=14\b", "VIDEO_MODE=14 is not selected")
    require(makefile, r"-DSCROLLING=1\b", "Mode 14 scrolling is not selected")
    require(makefile, r"-DSCREEN_TILES_H=20\b", "visible width is not 20 tiles")
    require(makefile, r"-DSCREEN_TILES_V=18\b", "visible height is not 18 tiles")
    require(makefile, r"-DVRAM_TILES_V=24\b", "scrolling VRAM height is not 24")
    require(makefile, r"\.noinit=0x800100\b", "VRAM section is not fixed at SRAM 0x0100")
    require(makefile, r"\.data=0x800400\b", ".data does not begin after 768-byte VRAM")
    require(makefile, r"avr-size -C --mcu=\$\(MCU\)",
            "normal Uzebox avr-size summary is not enabled")

    require(source, r"^#define GB_WIDTH 20$", "GB_WIDTH changed")
    require(source, r"^#define GB_HEIGHT 18$", "GB_HEIGHT changed")
    require(source, r"^#define VIEW_X 0$", "VIEW_X is not zero")
    require(source, r"^#define VIEW_Y 0$", "VIEW_Y is not zero")
    if re.search(r"MoveSprite\([^;]*\b240\s*,\s*240\b", source):
        raise AssertionError("Mode 3 sprite hiding coordinate remains")
    require(source, r"StartSong\(song\);",
            "kernel flash STREAM playback is not selected")
    for obsolete in ("sdCard", "SpiRam", "SongBuf", "service_music_stream"):
        if obsolete in source:
            raise AssertionError(f"obsolete external music path remains: {obsolete}")
    require(source, r"static void draw_mode_select_cursor\(void\)",
            "mode-select cursor updater is missing")
    require(source, r"pressed & \(BTN_UP \| BTN_DOWN\)",
            "mode-select cursor is not controlled by the D-pad")

    vram_size = 32 * 24

    require(mode_def, r"#define VRAM_TILES_H 32\b", "scrolling VRAM width is not 32")
    require(mode_def, r"#define SCREEN_TILES_H 20\b", "Mode 14 default width changed")
    require(mode_def, r"#define SCREEN_TILES_V 18\b", "Mode 14 default height changed")
    require(mode_def, r"#define CYCLES_PER_PIXELS 9\b", "Mode 14 pixel cadence changed")
    require(mode_core, r"screen_scrollX:\s*\.space 1", "Mode 3 scrollX name changed")
    require(mode_core, r"screen_scrollY:\s*\.space 1", "Mode 3 scrollY name changed")
    require(mode_core, r"screen_scrollHeight:\s*\.space 1", "Mode 3 scrollHeight name changed")

    checked = 0
    for relative, names in REQUIRED_MAPS.items():
        text = (ROOT / relative).read_text()
        for name in names:
            values = values_for_array(text, name)
            if len(values) != MAP_SIZE:
                raise AssertionError(f"{name} has {len(values)} entries, expected {MAP_SIZE}")
            if max(values, default=0) > 255:
                raise AssertionError(f"{name} contains a non-byte tile index")
            checked += 1

    print(f"PASS Mode 14 target configuration")
    print(f"PASS 20x18 viewport at tile origin 0,0")
    print(f"PASS 32x24 scrolling VRAM is {vram_size} bytes")
    print(f"PASS {checked} native 20x18 maps")
    print("PASS Mode 3 scrolling variable names retained")
    print("PASS kernel bufferless flash STREAM playback selected")
    print("PASS mode-select hand responds to Up/Down")
    print("PASS normal Uzebox program/data size summary enabled")


if __name__ == "__main__":
    main()
