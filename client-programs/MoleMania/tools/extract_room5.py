#!/usr/bin/env python3
"""Build the live Level 1-5 enemy-tutorial room assets."""

from __future__ import annotations

import argparse
from pathlib import Path

from PIL import Image, ImageDraw

from extract_first_room import (
    c_array,
    compose_room4_ball,
    compose_room5_enemy,
    compose_room5_heart,
    decode_cgb_tile,
    decode_dmg_tile,
    expand_rgb332,
    render_background,
)

BALL_CELLS = ((5, 1), (4, 5), (8, 5), (5, 6))
BALL_FLOOR_SOURCES = ((4, 1), (3, 5), (8, 4), (5, 5))
FIXED_HOLE_CELLS = ((1, 1), (8, 1), (8, 3), (8, 7))


def decode_map_tile(captures: Path, name: str, map_index: int) -> bytes:
    memory = (captures / f"{name}.memory.bin").read_bytes()
    tilemaps = (captures / f"{name}.tilemaps.bin").read_bytes()
    if (captures / f"{name}.bg-palette.bin").exists():
        attrs = (captures / f"{name}.tileattrs.bin").read_bytes()
        vram1 = (captures / f"{name}.vram-bank1.bin").read_bytes()
        palette = (captures / f"{name}.bg-palette.bin").read_bytes()
        return decode_cgb_tile(memory, vram1, tilemaps[map_index],
                               attrs[map_index], palette)
    return decode_dmg_tile(memory, tilemaps[map_index], memory[0xFF47])


def build_background(captures: Path) -> tuple[
        list[bytes], list[int], list[int], list[int], list[int], list[int]]:
    surface_name = "room5_start"
    surface_memory = (captures / f"{surface_name}.memory.bin").read_bytes()
    source_maps = (captures / f"{surface_name}.tilemaps.bin").read_bytes()
    surface_maps = bytearray(source_maps)
    is_cgb = (captures / f"{surface_name}.bg-palette.bin").exists()
    if is_cgb:
        surface_attrs = bytearray(
            (captures / f"{surface_name}.tileattrs.bin").read_bytes())
        surface_vram1 = (
            captures / f"{surface_name}.vram-bank1.bin").read_bytes()
        surface_palette = (
            captures / f"{surface_name}.bg-palette.bin").read_bytes()

    # The four balls become sprites. Restore their surface floor from adjacent
    # cells in the same texture family before deduplicating the room pack.
    for (dst_x, dst_y), (src_x, src_y) in zip(BALL_CELLS,
                                               BALL_FLOOR_SOURCES):
        for dy in range(2):
            for dx in range(2):
                dst = (dst_y * 2 + dy) * 32 + dst_x * 2 + dx
                src = (src_y * 2 + dy) * 32 + src_x * 2 + dx
                surface_maps[dst] = surface_maps[src]
                if is_cgb:
                    surface_attrs[dst] = surface_attrs[src]

    tiles: list[bytes] = []
    indices: dict[bytes, int] = {}

    def append(tile: bytes) -> int:
        if tile not in indices:
            indices[tile] = len(tiles)
            tiles.append(tile)
        return indices[tile]

    surface_map: list[int] = []
    for y in range(18):
        for x in range(20):
            map_index = y * 32 + x
            if is_cgb:
                tile = decode_cgb_tile(
                    surface_memory, surface_vram1, surface_maps[map_index],
                    surface_attrs[map_index], surface_palette)
            else:
                tile = decode_dmg_tile(surface_memory,
                                       surface_maps[map_index],
                                       surface_memory[0xFF47])
            surface_map.append(append(tile))

    under_name = "room5_under_start"
    under_map: list[int] = []
    for y in range(18):
        for x in range(20):
            under_map.append(append(decode_map_tile(
                captures, under_name, 0x400 + y * 32 + x)))

    surface_solid = []
    solid_ids = {0xA8, 0xD0, 0x20, 0xDC}
    for cell_y in range(9):
        for cell_x in range(10):
            tile_id = source_maps[cell_y * 64 + cell_x * 2]
            surface_solid.append(1 if tile_id in solid_ids else 0)

    under_maps = (captures / f"{under_name}.tilemaps.bin").read_bytes()
    under_solid = []
    for cell_y in range(9):
        for cell_x in range(10):
            tile_id = under_maps[0x400 + cell_y * 64 + cell_x * 2]
            under_solid.append(0 if tile_id in {0x54, 0x7C} else 1)

    hole_map = []
    for dy in range(2):
        for dx in range(2):
            hole_map.append(append(decode_map_tile(
                captures, surface_name, (1 * 2 + dy) * 32 + 1 * 2 + dx)))

    return (tiles, surface_map, under_map, hole_map, surface_solid,
            under_solid)


def overlay_frame(image: Image.Image, frame: bytes, x0: int, y0: int) -> None:
    for y in range(16):
        for x in range(16):
            color = frame[y * 16 + x]
            if color:
                image.putpixel((x0 + x, y0 + y), expand_rgb332(color))


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("captures", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--preview", type=Path)
    args = parser.parse_args()

    (tiles, surface, underground, hole_map, surface_solid,
     under_solid) = build_background(args.captures)
    sections = [
        "/* Generated by tools/extract_room5.py. Do not edit. */\n",
        "#ifndef MOLE_MANIA_ROOM5_ASSETS_H\n#define MOLE_MANIA_ROOM5_ASSETS_H\n",
        "#include <stdint.h>\n#include <avr/pgmspace.h>\n",
        "#define ROOM5_BALL_COUNT 4\n#define ROOM5_ENEMY_COUNT 2\n",
        c_array("room5_tiles", [value for tile in tiles for value in tile]),
        c_array("room5_map", surface, 20),
        c_array("room5_underground_map", underground, 20),
        c_array("room5_hole_map", hole_map, 2),
        c_array("room5_solid", surface_solid, 10),
        c_array("room5_underground_solid", under_solid, 10),
        c_array("room5_ball_start_cells",
                [value for cell in BALL_CELLS for value in cell], 8),
        c_array("room5_fixed_hole_cells",
                [value for cell in FIXED_HOLE_CELLS for value in cell], 8),
        "#endif\n",
    ]
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text("\n".join(sections))

    if args.preview:
        ball = compose_room4_ball(args.captures)
        live = render_background(tiles, surface)
        for x, y in BALL_CELLS:
            overlay_frame(live, ball, x * 16, y * 16)
        overlay_frame(live, compose_room5_enemy(
            args.captures, "room5_idle_045"), 48, 97)
        overlay_frame(live, compose_room5_enemy(
            args.captures, "room5_idle_075"), 80, 65)
        overlay_frame(live, compose_room5_heart(args.captures), 142, 126)
        original = Image.open(args.captures / "room5_start.ppm").convert("RGB")
        below = render_background(tiles, underground)
        canvas = Image.new("RGB", (480, 160), "white")
        draw = ImageDraw.Draw(canvas)
        for index, (label, image) in enumerate((
                ("native live surface", live),
                ("captured runtime", original),
                ("native underground", below))):
            canvas.paste(image, (index * 160, 0))
            draw.text((index * 160 + 3, 145), label, fill="black")
        args.preview.parent.mkdir(parents=True, exist_ok=True)
        canvas.save(args.preview)

    print(f"generated {len(tiles)} room tiles, "
          f"surface solids={sum(surface_solid)}, "
          f"underground solids={sum(under_solid)}, balls={len(BALL_CELLS)}")


if __name__ == "__main__":
    main()
