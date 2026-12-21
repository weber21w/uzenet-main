#!/usr/bin/env python3
"""Build the native Level 1-4 ball-tutorial room assets."""

from __future__ import annotations

import argparse
from pathlib import Path

from PIL import Image, ImageDraw

from extract_first_room import (
    c_array,
    compose_room4_ball,
    decode_cgb_tile,
    decode_dmg_tile,
    expand_rgb332,
    render_background,
)

BALL_CELLS = ((3, 1), (2, 3), (4, 5), (5, 7))
BALL_FLOOR_SOURCES = ((4, 1), (1, 3), (3, 5), (4, 7))
HOLE_CELL = (1, 7)


def build_background(captures: Path) -> tuple[
        list[bytes], list[int], list[int], list[int], list[int], list[int]]:
    name = "room4_start"
    memory = (captures / f"{name}.memory.bin").read_bytes()
    tilemaps = bytearray((captures / f"{name}.tilemaps.bin").read_bytes())
    is_cgb = (captures / f"{name}.bg-palette.bin").exists()
    if is_cgb:
        attrs = bytearray((captures / f"{name}.tileattrs.bin").read_bytes())
        vram_bank1 = (captures / f"{name}.vram-bank1.bin").read_bytes()
        raw_palette = (captures / f"{name}.bg-palette.bin").read_bytes()

    # Balls are runtime objects in the port. Restore the floor below each one
    # from a neighboring cell using the same room palette and texture family.
    for (dst_x, dst_y), (src_x, src_y) in zip(BALL_CELLS, BALL_FLOOR_SOURCES):
        for dy in range(2):
            for dx in range(2):
                dst = (dst_y * 2 + dy) * 32 + dst_x * 2 + dx
                src = (src_y * 2 + dy) * 32 + src_x * 2 + dx
                tilemaps[dst] = tilemaps[src]
                if is_cgb:
                    attrs[dst] = attrs[src]

    tiles: list[bytes] = []
    indices: dict[bytes, int] = {}
    tilemap: list[int] = []
    for y in range(18):
        for x in range(20):
            map_index = y * 32 + x
            if is_cgb:
                tile = decode_cgb_tile(memory, vram_bank1, tilemaps[map_index],
                                       attrs[map_index], raw_palette)
            else:
                tile = decode_dmg_tile(memory, tilemaps[map_index], memory[0xFF47])
            if tile not in indices:
                indices[tile] = len(tiles)
                tiles.append(tile)
            tilemap.append(indices[tile])

    # 0xa8 is water/border, 0xd0 is a stump, 0x20 is a sign, and 0xdc is
    # the intact exit block. Floors, the reset hole, and object cells are open.
    solid_ids = {0xA8, 0xD0, 0x20, 0xDC}
    source_maps = (captures / f"{name}.tilemaps.bin").read_bytes()
    solid = []
    for cell_y in range(9):
        for cell_x in range(10):
            raw_id = source_maps[(cell_y * 2) * 32 + cell_x * 2]
            solid.append(1 if raw_id in solid_ids else 0)
    under_name = "room4_route_fixed_hole_under"
    under_memory = (captures / f"{under_name}.memory.bin").read_bytes()
    under_maps = (captures / f"{under_name}.tilemaps.bin").read_bytes()
    under_is_cgb = (captures / f"{under_name}.bg-palette.bin").exists()
    if under_is_cgb:
        under_attrs = (captures / f"{under_name}.tileattrs.bin").read_bytes()
        under_vram1 = (captures / f"{under_name}.vram-bank1.bin").read_bytes()
        under_palette = (captures / f"{under_name}.bg-palette.bin").read_bytes()

    underground_map = []
    for y in range(18):
        for x in range(20):
            map_index = 0x400 + y * 32 + x
            tile_id = under_maps[map_index]
            if under_is_cgb:
                tile = decode_cgb_tile(under_memory, under_vram1, tile_id,
                                       under_attrs[map_index], under_palette)
            else:
                tile = decode_dmg_tile(under_memory, tile_id,
                                       under_memory[0xFF47])
            if tile not in indices:
                indices[tile] = len(tiles)
                tiles.append(tile)
            underground_map.append(indices[tile])

    underground_solid = []
    for cell_y in range(9):
        for cell_x in range(10):
            source = 0x400 + cell_y * 64 + cell_x * 2
            is_open = under_maps[source] == 0x54 or (cell_x, cell_y) == HOLE_CELL
            underground_solid.append(0 if is_open else 1)

    hole_name = "room4_route_after_ball4"
    hole_memory = (captures / f"{hole_name}.memory.bin").read_bytes()
    hole_maps = (captures / f"{hole_name}.tilemaps.bin").read_bytes()
    hole_is_cgb = (captures / f"{hole_name}.bg-palette.bin").exists()
    if hole_is_cgb:
        hole_attrs = (captures / f"{hole_name}.tileattrs.bin").read_bytes()
        hole_vram1 = (captures / f"{hole_name}.vram-bank1.bin").read_bytes()
        hole_palette = (captures / f"{hole_name}.bg-palette.bin").read_bytes()
    hole_map = []
    for dy in range(2):
        for dx in range(2):
            map_index = (1 * 2 + dy) * 32 + 2 * 2 + dx
            tile_id = hole_maps[map_index]
            if hole_is_cgb:
                tile = decode_cgb_tile(hole_memory, hole_vram1, tile_id,
                                       hole_attrs[map_index], hole_palette)
            else:
                tile = decode_dmg_tile(hole_memory, tile_id,
                                       hole_memory[0xFF47])
            if tile not in indices:
                indices[tile] = len(tiles)
                tiles.append(tile)
            hole_map.append(indices[tile])

    return (tiles, tilemap, underground_map, hole_map, solid,
            underground_solid)


def rgb332_capture(path: Path) -> Image.Image:
    source = Image.open(path).convert("RGB")
    result = Image.new("RGB", source.size)
    for y in range(source.height):
        for x in range(source.width):
            r, g, b = source.getpixel((x, y))
            packed = (r >> 5) | ((g >> 2) & 0x38) | ((b << 3) & 0xC0)
            result.putpixel((x, y), expand_rgb332(packed))
    return result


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

    (tiles, tilemap, underground_map, hole_map, solid,
     underground_solid) = build_background(args.captures)
    sections = [
        "/* Generated by tools/extract_room4.py. Do not edit. */\n",
        "#ifndef MOLE_MANIA_ROOM4_ASSETS_H\n#define MOLE_MANIA_ROOM4_ASSETS_H\n",
        "#include <stdint.h>\n#include <avr/pgmspace.h>\n",
        "#define ROOM4_BALL_COUNT 4\n",
        c_array("room4_tiles", [value for tile in tiles for value in tile]),
        c_array("room4_map", tilemap, 20),
        c_array("room4_underground_map", underground_map, 20),
        c_array("room4_hole_map", hole_map, 2),
        c_array("room4_solid", solid, 10),
        c_array("room4_underground_solid", underground_solid, 10),
        c_array("room4_ball_start_cells",
                [value for cell in BALL_CELLS for value in cell], 8),
        c_array("room4_hole_cell", list(HOLE_CELL), 2),
        "#endif\n",
    ]
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text("\n".join(sections))

    if args.preview:
        names = (
            ("room4_start", "room start"),
            ("room4_ball_push_1", "push"),
            ("room4_ball_charged", "charged grab"),
            ("room4_ball_flip_right", "flip / throw"),
            ("room4_ball_pull", "pull"),
        )
        panels = [rgb332_capture(args.captures / f"{name}.ppm")
                  for name, _ in names]
        base = render_background(tiles, tilemap)
        ball = compose_room4_ball(args.captures)
        for x, y in BALL_CELLS:
            overlay_frame(base, ball, x * 16, y * 16)
        panels.insert(0, render_background(tiles, underground_map))
        panels.insert(0, base)
        labels = ("converted native room", "converted underground") + tuple(
            label for _, label in names)
        canvas = Image.new("RGB", (640, 320), "white")
        draw = ImageDraw.Draw(canvas)
        for index, (label, image) in enumerate(zip(labels, panels)):
            column = index % 4
            row = index // 4
            canvas.paste(image, (column * 160, row * 160))
            draw.text((column * 160 + 3, row * 160 + 145), label, fill="black")
        args.preview.parent.mkdir(parents=True, exist_ok=True)
        canvas.save(args.preview)

    print(f"generated {len(tiles)} room tiles, surface solids={sum(solid)}, "
          f"underground solids={sum(underground_solid)}, balls={len(BALL_CELLS)}")


if __name__ == "__main__":
    main()
