#!/usr/bin/env python3
"""Build a data-driven room manifest and composite preview from captures."""

from __future__ import annotations

import argparse
import json
from pathlib import Path

from PIL import Image, ImageDraw

WALL_IDS = {0xA8, 0xD0, 0x20}


def room_cells(tilemaps: bytes, offset: int = 0) -> list[int]:
    return [tilemaps[offset + y * 64 + x * 2]
            for y in range(9) for x in range(10)]


def exits(cells: list[int]) -> list[dict[str, int | str]]:
    result = []
    for x in range(10):
        if cells[x] not in WALL_IDS:
            result.append({"x": x, "y": 0, "direction": "up"})
        if cells[8 * 10 + x] not in WALL_IDS:
            result.append({"x": x, "y": 8, "direction": "down"})
    for y in range(9):
        if cells[y * 10] not in WALL_IDS:
            result.append({"x": 0, "y": y, "direction": "left"})
        if cells[y * 10 + 9] not in WALL_IDS:
            result.append({"x": 9, "y": y, "direction": "right"})
    return result


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("captures", type=Path)
    parser.add_argument("manifest", type=Path)
    parser.add_argument("--preview", type=Path)
    parser.add_argument("--level", type=int, default=1)
    parser.add_argument("--width", type=int, default=4)
    parser.add_argument("--height", type=int, default=4)
    args = parser.parse_args()

    rooms = []
    canvas = Image.new("RGB", (args.width * 320, args.height * 144), "black")
    draw = ImageDraw.Draw(canvas)
    for room in range(args.width * args.height):
        prefix = f"level{args.level}_room_{room:02}"
        surface = args.captures / f"{prefix}_surface.tilemaps.bin"
        if not surface.exists():
            raise FileNotFoundError(surface)
        surface_cells = room_cells(surface.read_bytes())
        underground_file = args.captures / f"{prefix}_underground.tilemaps.bin"
        underground_cells = (room_cells(underground_file.read_bytes(), 0x400)
                             if underground_file.exists() else None)
        rooms.append({
            "room": room,
            "grid_x": room % args.width,
            "grid_y": room // args.width,
            "surface_cells": surface_cells,
            "underground_cells": underground_cells,
            "surface_exits": exits(surface_cells),
            "surface_cell_ids": sorted(set(surface_cells)),
            "underground_cell_ids": (sorted(set(underground_cells))
                                     if underground_cells else []),
        })

        x0 = (room % args.width) * 320
        y0 = (room // args.width) * 144
        surface_image = Image.open(args.captures / f"{prefix}_surface.ppm").convert("RGB")
        canvas.paste(surface_image, (x0, y0))
        if underground_file.exists():
            under_image = Image.open(args.captures / f"{prefix}_underground.ppm").convert("RGB")
            canvas.paste(under_image, (x0 + 160, y0))
        draw.text((x0 + 2, y0 + 2), f"{room:02} S", fill="white", stroke_width=1,
                  stroke_fill="black")
        draw.text((x0 + 162, y0 + 2), f"{room:02} U", fill="white", stroke_width=1,
                  stroke_fill="black")

    result = {
        "format": "Mole Mania native-room manifest v1",
        "level": args.level,
        "grid_width": args.width,
        "grid_height": args.height,
        "room_count": len(rooms),
        "rooms": rooms,
    }
    args.manifest.parent.mkdir(parents=True, exist_ok=True)
    args.manifest.write_text(json.dumps(result, indent=2) + "\n")
    if args.preview:
        args.preview.parent.mkdir(parents=True, exist_ok=True)
        canvas.save(args.preview)
    print(f"built Level {args.level} manifest with {len(rooms)} rooms")


if __name__ == "__main__":
    main()
