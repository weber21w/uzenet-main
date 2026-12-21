#!/usr/bin/env python3
"""Build native colored assets for the Level 1-2 and 1-3 route rooms."""

from __future__ import annotations

import argparse
from dataclasses import dataclass
from pathlib import Path

from PIL import Image, ImageDraw

from extract_first_room import (
    c_array,
    decode_cgb_tile,
    decode_dmg_tile,
    render_background,
)


@dataclass(frozen=True)
class RoomSpec:
    prefix: str
    above_capture: str
    underground_capture: str
    hole_capture: str
    hole_cell: tuple[int, int]
    exit_cell: tuple[int, int]


ROOMS = (
    RoomSpec("room2", "room2_start", "room2_below_1", "room2_above_2",
             (2, 5), (1, 0)),
    RoomSpec("room3", "room3_start", "room3_below_1", "room3_above_2",
             (2, 7), (7, 0)),
)

# Muddy's original collision box can pass narrow eight-pixel lanes between
# adjacent 16-pixel scenery cells. The native prototype moves on a 16-pixel
# grid, so these bridge cells preserve the same route topology.
ROUTE_BRIDGES = {
    "room2": {
        "above": ((7, 4),),
        "underground": ((5, 1),),
    },
    "room3": {
        "above": ((3, 5), (6, 3)),
        "underground": (),
    },
}


def decode_map(captures: Path, capture: str, map_offset: int,
               tiles: list[bytes], indices: dict[bytes, int]) -> tuple[list[int], bytes]:
    memory = (captures / f"{capture}.memory.bin").read_bytes()
    tilemaps = (captures / f"{capture}.tilemaps.bin").read_bytes()
    is_cgb = (captures / f"{capture}.bg-palette.bin").exists()
    if is_cgb:
        attrs = (captures / f"{capture}.tileattrs.bin").read_bytes()
        vram_bank1 = (captures / f"{capture}.vram-bank1.bin").read_bytes()
        raw_palette = (captures / f"{capture}.bg-palette.bin").read_bytes()

    result = []
    for y in range(18):
        for x in range(20):
            source = map_offset + y * 32 + x
            tile_id = tilemaps[source]
            if is_cgb:
                tile = decode_cgb_tile(memory, vram_bank1, tile_id,
                                       attrs[source], raw_palette)
            else:
                tile = decode_dmg_tile(memory, tile_id, memory[0xFF47])
            if tile not in indices:
                indices[tile] = len(tiles)
                tiles.append(tile)
            result.append(indices[tile])
    return result, tilemaps


def append_hole(captures: Path, spec: RoomSpec, tiles: list[bytes],
                indices: dict[bytes, int]) -> list[int]:
    name = spec.hole_capture
    memory = (captures / f"{name}.memory.bin").read_bytes()
    tilemaps = (captures / f"{name}.tilemaps.bin").read_bytes()
    is_cgb = (captures / f"{name}.bg-palette.bin").exists()
    if is_cgb:
        attrs = (captures / f"{name}.tileattrs.bin").read_bytes()
        vram_bank1 = (captures / f"{name}.vram-bank1.bin").read_bytes()
        raw_palette = (captures / f"{name}.bg-palette.bin").read_bytes()

    mapping = []
    cell_x, cell_y = spec.hole_cell
    for dy in range(2):
        for dx in range(2):
            source = (cell_y * 2 + dy) * 32 + cell_x * 2 + dx
            tile_id = tilemaps[source]
            if is_cgb:
                tile = decode_cgb_tile(memory, vram_bank1, tile_id,
                                       attrs[source], raw_palette)
            else:
                tile = decode_dmg_tile(memory, tile_id, memory[0xFF47])
            if tile not in indices:
                indices[tile] = len(tiles)
                tiles.append(tile)
            mapping.append(indices[tile])
    return mapping


def collision_map(tilemaps: bytes, map_offset: int, floor_id: int) -> list[int]:
    result = []
    for cell_y in range(9):
        for cell_x in range(10):
            source = map_offset + cell_y * 64 + cell_x * 2
            result.append(0 if tilemaps[source] == floor_id else 1)
    return result


def draw_hole(image: Image.Image, tiles: list[bytes], mapping: list[int],
              cell: tuple[int, int]) -> None:
    cell_x, cell_y = cell
    for dy in range(2):
        for dx in range(2):
            tile = tiles[mapping[dy * 2 + dx]]
            for y in range(8):
                for x in range(8):
                    color = tile[y * 8 + x]
                    rgb = ((color & 7) * 255 // 7,
                           ((color >> 3) & 7) * 255 // 7,
                           ((color >> 6) & 3) * 255 // 3)
                    image.putpixel((cell_x * 16 + dx * 8 + x,
                                    cell_y * 16 + dy * 8 + y), rgb)


def build_room(captures: Path, spec: RoomSpec) -> dict[str, object]:
    tiles: list[bytes] = []
    indices: dict[bytes, int] = {}
    above_map, above_tilemaps = decode_map(
        captures, spec.above_capture, 0, tiles, indices)
    underground_map, underground_tilemaps = decode_map(
        captures, spec.underground_capture, 0x400, tiles, indices)
    hole_map = append_hole(captures, spec, tiles, indices)

    # The route rooms reuse the same grass and tunnel-floor IDs as Level 1-1.
    above_solid = collision_map(above_tilemaps, 0, 0x9F)
    underground_solid = collision_map(underground_tilemaps, 0x400, 0x54)
    for x, y in ROUTE_BRIDGES[spec.prefix]["above"]:
        above_solid[y * 10 + x] = 0
    for x, y in ROUTE_BRIDGES[spec.prefix]["underground"]:
        underground_solid[y * 10 + x] = 0
    return {
        "tiles": tiles,
        "above_map": above_map,
        "underground_map": underground_map,
        "hole_map": hole_map,
        "above_solid": above_solid,
        "underground_solid": underground_solid,
    }


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("captures", type=Path)
    parser.add_argument("output", type=Path)
    parser.add_argument("--preview", type=Path)
    args = parser.parse_args()

    rooms = [(spec, build_room(args.captures, spec)) for spec in ROOMS]
    sections = [
        "/* Generated by tools/extract_level1_rooms.py. Do not edit. */\n",
        "#ifndef MOLE_MANIA_LEVEL1_ROOMS_ASSETS_H\n"
        "#define MOLE_MANIA_LEVEL1_ROOMS_ASSETS_H\n",
        "#include <stdint.h>\n#include <avr/pgmspace.h>\n",
    ]
    for spec, room in rooms:
        prefix = f"level1_{spec.prefix}"
        tiles = room["tiles"]
        sections.extend((
            c_array(f"{prefix}_tiles", [value for tile in tiles for value in tile]),
            c_array(f"{prefix}_above_map", room["above_map"], 20),
            c_array(f"{prefix}_underground_map", room["underground_map"], 20),
            c_array(f"{prefix}_hole_map", room["hole_map"], 2),
            c_array(f"{prefix}_above_solid", room["above_solid"], 10),
            c_array(f"{prefix}_underground_solid", room["underground_solid"], 10),
            c_array(f"{prefix}_exit_cell", list(spec.exit_cell), 2),
        ))
    sections.append("#endif\n")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text("\n".join(sections))

    if args.preview:
        canvas = Image.new("RGB", (320, 320), "white")
        draw = ImageDraw.Draw(canvas)
        for room_index, (spec, room) in enumerate(rooms):
            tiles = room["tiles"]
            surface = render_background(tiles, room["above_map"])
            draw_hole(surface, tiles, room["hole_map"], spec.hole_cell)
            underground = render_background(tiles, room["underground_map"])
            panels = ((surface, f"Level 1-{room_index + 2} surface + hole"),
                      (underground, f"Level 1-{room_index + 2} underground"))
            for column, (image, label) in enumerate(panels):
                x = column * 160
                y = room_index * 160
                canvas.paste(image, (x, y))
                draw.text((x + 3, y + 145), label, fill="black")
        args.preview.parent.mkdir(parents=True, exist_ok=True)
        canvas.save(args.preview)

    summary = []
    for spec, room in rooms:
        summary.append(
            f"{spec.prefix}: tiles={len(room['tiles'])}, "
            f"above solids={sum(room['above_solid'])}, "
            f"underground solids={sum(room['underground_solid'])}")
    print("; ".join(summary))


if __name__ == "__main__":
    main()
