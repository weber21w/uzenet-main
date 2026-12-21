#!/usr/bin/env python3
"""Build native first-room backgrounds, collisions, and Muddy sprites.

The extractor accepts either the original monochrome runtime capture or a CGB
colorization capture. CGB palette, tile-attribute, flip, and VRAM-bank state is
flattened into Uzebox RGB332 tiles.
"""

from __future__ import annotations

import argparse
from pathlib import Path
from PIL import Image, ImageDraw

RGB = (
    (239, 255, 222),
    (173, 215, 148),
    (82, 146, 115),
    (24, 52, 66),
)


def rgb332(rgb: tuple[int, int, int]) -> int:
    r, g, b = rgb
    return (r >> 5) | ((g >> 2) & 0x38) | ((b << 3) & 0xC0)


UZEBOX_COLORS = tuple(rgb332(c) for c in RGB)


def c_array(name: str, values: list[int], columns: int = 16, ctype: str = "uint8_t") -> str:
    rows = []
    for start in range(0, len(values), columns):
        rows.append("    " + ",".join(f"0x{x:02x}" for x in values[start:start + columns]))
    return f"static const {ctype} PROGMEM {name}[] = {{\n" + ",\n".join(rows) + "\n};\n"


def decode_dmg_tile(memory: bytes, tile_id: int, palette: int) -> bytes:
    signed_id = tile_id if tile_id < 128 else tile_id - 256
    offset = 0x9000 + signed_id * 16
    pixels = []
    for y in range(8):
        low, high = memory[offset + y * 2:offset + y * 2 + 2]
        for x in range(8):
            bit = 7 - x
            color = ((low >> bit) & 1) | (((high >> bit) & 1) << 1)
            shade = (palette >> (color * 2)) & 3
            pixels.append(UZEBOX_COLORS[shade])
    return bytes(pixels)


def gbc_rgb(value: int) -> tuple[int, int, int]:
    """Match the Gambatte-style GBC LCD transform used by serverboy."""
    r = value & 0x1F
    g = (value >> 5) & 0x1F
    b = (value >> 10) & 0x1F
    return ((r * 13 + g * 2 + b) >> 1,
            (g * 3 + b) * 2,
            (r * 3 + g * 2 + b * 11) >> 1)


def gbc_palette_color(raw: bytes, palette: int, color: int) -> int:
    offset = (palette * 4 + color) * 2
    value = raw[offset] | (raw[offset + 1] << 8)
    return rgb332(gbc_rgb(value))


def decode_cgb_tile(memory: bytes, vram_bank1: bytes, tile_id: int, attr: int,
                    raw_palette: bytes) -> bytes:
    if memory[0xFF40] & 0x10:
        offset = tile_id * 16
    else:
        signed_id = tile_id if tile_id < 128 else tile_id - 256
        offset = 0x1000 + signed_id * 16
    vram = vram_bank1 if attr & 0x08 else memory[0x8000:0xA000]
    palette = attr & 0x07
    pixels = []
    for dst_y in range(8):
        src_y = 7 - dst_y if attr & 0x40 else dst_y
        low, high = vram[offset + src_y * 2:offset + src_y * 2 + 2]
        for dst_x in range(8):
            src_x = 7 - dst_x if attr & 0x20 else dst_x
            bit = 7 - src_x
            color = ((low >> bit) & 1) | (((high >> bit) & 1) << 1)
            pixels.append(gbc_palette_color(raw_palette, palette, color))
    return bytes(pixels)


def build_background(captures: Path) -> tuple[list[bytes], list[int], list[int], bytes]:
    above_memory = (captures / "first_room_above.memory.bin").read_bytes()
    tilemaps = (captures / "first_room_above.tilemaps.bin").read_bytes()
    color = (captures / "first_room_above.bg-palette.bin").exists()
    if color:
        tileattrs = (captures / "first_room_above.tileattrs.bin").read_bytes()
        states = []
        for name in ("first_room_above", "first_room_underground"):
            states.append((
                (captures / f"{name}.memory.bin").read_bytes(),
                (captures / f"{name}.vram-bank1.bin").read_bytes(),
                (captures / f"{name}.bg-palette.bin").read_bytes(),
            ))

    tiles: list[bytes] = []
    indices: dict[bytes, int] = {}
    maps = []
    for layer, map_offset in enumerate((0, 0x400)):
        tilemap = []
        for y in range(18):
            for x in range(20):
                map_index = map_offset + y * 32 + x
                raw_id = tilemaps[map_index]
                if color:
                    memory, vram_bank1, raw_palette = states[layer]
                    tile = decode_cgb_tile(memory, vram_bank1, raw_id,
                                           tileattrs[map_index], raw_palette)
                else:
                    tile = decode_dmg_tile(above_memory, raw_id,
                                           above_memory[0xFF47])
                if tile not in indices:
                    indices[tile] = len(tiles)
                    tiles.append(tile)
                tilemap.append(indices[tile])
        maps.append(tilemap)
    return tiles, maps[0], maps[1], tilemaps


def collision_map(tilemaps: bytes, map_offset: int, floor_id: int) -> list[int]:
    result = []
    for cell_y in range(9):
        for cell_x in range(10):
            tile_id = tilemaps[map_offset + cell_y * 64 + cell_x * 2]
            result.append(0 if tile_id == floor_id else 1)
    return result


def build_hole_map(captures: Path, tiles: list[bytes]) -> list[int]:
    """Extract the 2x2 surface hole created at the captured starting cell."""
    name = "first_room_peek_a"
    memory = (captures / f"{name}.memory.bin").read_bytes()
    tilemaps = (captures / f"{name}.tilemaps.bin").read_bytes()
    is_cgb = (captures / f"{name}.bg-palette.bin").exists()
    if is_cgb:
        attrs = (captures / f"{name}.tileattrs.bin").read_bytes()
        vram_bank1 = (captures / f"{name}.vram-bank1.bin").read_bytes()
        raw_palette = (captures / f"{name}.bg-palette.bin").read_bytes()
    indices = {tile: index for index, tile in enumerate(tiles)}
    mapping = []
    for dy in range(2):
        for dx in range(2):
            map_index = (5 * 2 + dy) * 32 + 5 * 2 + dx
            tile_id = tilemaps[map_index]
            if is_cgb:
                tile = decode_cgb_tile(memory, vram_bank1, tile_id,
                                       attrs[map_index], raw_palette)
            else:
                tile = decode_dmg_tile(memory, tile_id, memory[0xFF47])
            if tile not in indices:
                indices[tile] = len(tiles)
                tiles.append(tile)
            mapping.append(indices[tile])
    return mapping


def compose_player(captures: Path, name: str) -> bytes:
    memory = (captures / f"{name}.memory.bin").read_bytes()
    is_cgb = (captures / f"{name}.obj-palette.bin").exists()
    vram_bank1 = b""
    raw_palette = b""
    if is_cgb:
        vram_bank1 = (captures / f"{name}.vram-bank1.bin").read_bytes()
        raw_palette = (captures / f"{name}.obj-palette.bin").read_bytes()
    oam = memory[0xFE00:0xFE10]
    entries = []
    for index in range(4):
        y, x, tile, flags = oam[index * 4:index * 4 + 4]
        entries.append((x - 8, y - 16, tile, flags))
    left = min(x for x, _, _, _ in entries)
    top = min(y for _, y, _, _ in entries)
    right = max(x + 8 for x, _, _, _ in entries)
    bottom = max(y + 8 for _, y, _, _ in entries)
    if (right - left, bottom - top) != (16, 16):
        raise ValueError(f"unexpected player bounds: {(left, top, right, bottom)}")

    output = [0] * 256
    # Lower OAM indexes have priority, so draw them last.
    for x, y, tile_id, flags in reversed(entries):
        if is_cgb:
            palette_index = flags & 0x07
            vram = vram_bank1 if flags & 0x08 else memory[0x8000:0xA000]
            tile_offset = tile_id * 16
        else:
            palette = memory[0xFF49] if flags & 0x10 else memory[0xFF48]
            vram = memory
            tile_offset = 0x8000 + tile_id * 16
        for dst_y in range(8):
            src_y = 7 - dst_y if flags & 0x40 else dst_y
            low, high = vram[tile_offset + src_y * 2:tile_offset + src_y * 2 + 2]
            for dst_x in range(8):
                src_x = dst_x if flags & 0x20 else 7 - dst_x
                # Bit addressing is mirrored when the OBJ X-flip flag is set.
                color_index = ((low >> src_x) & 1) | (((high >> src_x) & 1) << 1)
                if color_index == 0:
                    continue
                if raw_palette:
                    uzebox_color = gbc_palette_color(raw_palette, palette_index, color_index)
                else:
                    shade = (palette >> (color_index * 2)) & 3
                    uzebox_color = UZEBOX_COLORS[shade]
                output[(y - top + dst_y) * 16 + (x - left + dst_x)] = uzebox_color
    return bytes(output)


def compose_oam_object(captures: Path, name: str, select) -> bytes:
    """Flatten a selected 16x16 CGB/DMG OAM object into one masked frame."""
    memory = (captures / f"{name}.memory.bin").read_bytes()
    is_cgb = (captures / f"{name}.obj-palette.bin").exists()
    vram_bank1 = b""
    raw_palette = b""
    if is_cgb:
        vram_bank1 = (captures / f"{name}.vram-bank1.bin").read_bytes()
        raw_palette = (captures / f"{name}.obj-palette.bin").read_bytes()
    entries = []
    for index in range(40):
        y, x, tile, flags = memory[0xFE00 + index * 4:0xFE04 + index * 4]
        entry = (x - 8, y - 16, tile, flags, index)
        if x and y and select(entry):
            entries.append(entry)
    if len(entries) != 4:
        raise ValueError(f"expected four OAM pieces for {name}, got {entries}")
    left = min(x for x, _, _, _, _ in entries)
    top = min(y for _, y, _, _, _ in entries)
    right = max(x + 8 for x, _, _, _, _ in entries)
    bottom = max(y + 8 for _, y, _, _, _ in entries)
    if (right - left, bottom - top) != (16, 16):
        raise ValueError(f"unexpected {name} bounds: {(left, top, right, bottom)}")

    output = [0] * 256
    for x, y, tile_id, flags, _ in reversed(entries):
        if is_cgb:
            palette_index = flags & 0x07
            vram = vram_bank1 if flags & 0x08 else memory[0x8000:0xA000]
            tile_offset = tile_id * 16
        else:
            palette = memory[0xFF49] if flags & 0x10 else memory[0xFF48]
            vram = memory
            tile_offset = 0x8000 + tile_id * 16
        for dst_y in range(8):
            src_y = 7 - dst_y if flags & 0x40 else dst_y
            low, high = vram[tile_offset + src_y * 2:tile_offset + src_y * 2 + 2]
            for dst_x in range(8):
                src_x = dst_x if flags & 0x20 else 7 - dst_x
                color_index = ((low >> src_x) & 1) | (((high >> src_x) & 1) << 1)
                if color_index == 0:
                    continue
                if raw_palette:
                    color = gbc_palette_color(raw_palette, palette_index,
                                              color_index)
                else:
                    shade = (palette >> (color_index * 2)) & 3
                    color = UZEBOX_COLORS[shade]
                # Mode 3 reserves zero for sprite transparency.
                output[(y - top + dst_y) * 16 + (x - left + dst_x)] = color or 1
    return bytes(output)


def compose_room5_enemy(captures: Path, name: str) -> bytes:
    return compose_oam_object(
        captures, name,
        lambda entry: 32 <= entry[0] < 72 and entry[1] < 128 and
        entry[2] < 12)


def compose_room6_enemy(captures: Path, name: str) -> bytes:
    """Capture the first four-piece blue patrol object in B2."""
    return compose_oam_object(
        captures, name, lambda entry: 8 <= entry[4] < 12)


def compose_room5_heart(captures: Path) -> bytes:
    return compose_oam_object(
        captures, "room5_start",
        lambda entry: entry[0] >= 136 and entry[1] >= 120 and
        entry[2] in (0x45, 0x46))


def heart_at_health(frame: bytes, health: int) -> bytes:
    """Keep the captured outline while emptying the pink fill in quarters."""
    result = bytearray(frame)
    colors = sorted(set(frame))
    fill = max(colors, key=lambda color: (
        expand_rgb332(color)[0] + expand_rgb332(color)[2] -
        2 * expand_rgb332(color)[1]))
    white = max(colors, key=lambda color: sum(expand_rgb332(color)))
    fill_columns = sorted({index % 16 for index, color in enumerate(frame)
                           if color == fill})
    keep = (len(fill_columns) * health + 3) // 4
    allowed = set(fill_columns[:keep])
    for index, color in enumerate(result):
        if color == fill and index % 16 not in allowed:
            result[index] = white
    return bytes(result)


def frame_tiles(frame: bytes) -> list[bytes]:
    return [
        bytes(frame[(ty * 8 + y) * 16 + tx * 8 + x]
              for y in range(8) for x in range(8))
        for ty in range(2) for tx in range(2)
    ]


def mirror_frame(frame: bytes) -> bytes:
    return bytes(frame[y * 16 + (15 - x)] for y in range(16) for x in range(16))


def compose_room4_ball(captures: Path) -> bytes:
    """Turn the lower Level 1-4 ball background cell into a masked sprite."""
    name = "room4_start"
    memory = (captures / f"{name}.memory.bin").read_bytes()
    tilemaps = (captures / f"{name}.tilemaps.bin").read_bytes()
    is_cgb = (captures / f"{name}.bg-palette.bin").exists()
    if is_cgb:
        attrs = (captures / f"{name}.tileattrs.bin").read_bytes()
        vram_bank1 = (captures / f"{name}.vram-bank1.bin").read_bytes()
        raw_palette = (captures / f"{name}.bg-palette.bin").read_bytes()
    source = [0] * 256
    for dy in range(2):
        for dx in range(2):
            map_index = (7 * 2 + dy) * 32 + 5 * 2 + dx
            if is_cgb:
                tile = decode_cgb_tile(memory, vram_bank1, tilemaps[map_index],
                                       attrs[map_index], raw_palette)
            else:
                tile = decode_dmg_tile(memory, tilemaps[map_index], memory[0xFF47])
            for y in range(8):
                for x in range(8):
                    source[(dy * 8 + y) * 16 + dx * 8 + x] = tile[y * 8 + x]

    output = [0] * 256
    for y in range(16):
        row = source[y * 16:(y + 1) * 16]
        opaque = [x for x, color in enumerate(row) if color == 0]
        if not opaque:
            continue
        left, right = min(opaque), max(opaque)
        for x in range(left, right + 1):
            # Mode 3 reserves zero for sprite transparency. A one-bit red value
            # is visually near-black on Uzebox while remaining opaque.
            output[y * 16 + x] = 1 if row[x] == 0 else row[x]
    return bytes(output)


def expand_rgb332(color: int) -> tuple[int, int, int]:
    return ((color & 7) * 255 // 7, ((color >> 3) & 7) * 255 // 7,
            ((color >> 6) & 3) * 255 // 3)


def render_background(tiles: list[bytes], tilemap: list[int]) -> Image.Image:
    image = Image.new("RGB", (160, 144))
    for ty in range(18):
        for tx in range(20):
            tile = tiles[tilemap[ty * 20 + tx]]
            for y in range(8):
                for x in range(8):
                    image.putpixel((tx * 8 + x, ty * 8 + y), expand_rgb332(tile[y * 8 + x]))
    return image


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

    bg_tiles, above_map, underground_map, tilemaps = build_background(args.captures)
    hole_map = build_hole_map(args.captures, bg_tiles)
    above_solid = collision_map(tilemaps, 0, 0x9F)
    underground_solid = collision_map(tilemaps, 0x400, 0x54)

    frame_names = (
        "first_room_left",
        "first_room_right",
        "first_room_walk_left",
        "first_room_walk_right",
        "first_room_underground",
    )
    frames = []
    for name in frame_names:
        frames.append(compose_player(args.captures, name))
    for name in ("first_room_empty_grab_early", "first_room_empty_grab_middle",
                 "first_room_empty_grab_late"):
        frame = compose_player(args.captures, name)
        frames.extend((frame, mirror_frame(frame)))
    frames.extend((compose_player(args.captures, "first_room_peek_a"),
                   compose_player(args.captures, "first_room_peek_b")))

    room4_present = (args.captures / "room4_start.memory.bin").exists()
    if room4_present:
        frame = compose_player(args.captures, "room4_ball_charged")
        frames.extend((frame, mirror_frame(frame)))
        frames.append(compose_room4_ball(args.captures))

    room5_present = (args.captures / "room5_idle_015.memory.bin").exists()
    if room5_present:
        for name in ("room5_idle_060", "room5_idle_045",
                     "room5_idle_075", "room5_idle_090"):
            frames.append(compose_room5_enemy(args.captures, name))
        heart = compose_room5_heart(args.captures)
        for health in range(4, -1, -1):
            frames.append(heart_at_health(heart, health))

    room6_present = (args.captures / "room6_idle_015.memory.bin").exists()
    if room6_present:
        for name in ("room6_idle_015", "room6_idle_030"):
            frame = compose_room6_enemy(args.captures, name)
            frames.extend((frame, mirror_frame(frame)))

    sprite_tiles: list[bytes] = []
    sprite_ids: dict[bytes, int] = {}
    sprite_maps = []
    for frame in frames:
        mapping = []
        for tile in frame_tiles(frame):
            if tile not in sprite_ids:
                sprite_ids[tile] = len(sprite_tiles)
                sprite_tiles.append(tile)
            mapping.append(sprite_ids[tile])
        sprite_maps.append(mapping)

    sections = [
        "/* Generated by tools/extract_first_room.py. Do not edit. */\n",
        "#ifndef MOLE_MANIA_FIRST_ROOM_ASSETS_H\n#define MOLE_MANIA_FIRST_ROOM_ASSETS_H\n",
        "#include <stdint.h>\n#include <avr/pgmspace.h>\n",
        c_array("first_room_tiles", [b for tile in bg_tiles for b in tile]),
        c_array("first_room_above_map", above_map, 20),
        c_array("first_room_underground_map", underground_map, 20),
        c_array("first_room_hole_map", hole_map, 2),
        c_array("first_room_above_solid", above_solid, 10),
        c_array("first_room_underground_solid", underground_solid, 10),
        c_array("muddy_sprite_tiles", [b for tile in sprite_tiles for b in tile]),
    ]
    map_names = (
        "muddy_left_map",
        "muddy_right_map",
        "muddy_walk_left_map",
        "muddy_walk_right_map",
        "muddy_underground_map",
        "muddy_empty_grab_early_left_map",
        "muddy_empty_grab_early_right_map",
        "muddy_empty_grab_middle_left_map",
        "muddy_empty_grab_middle_right_map",
        "muddy_empty_grab_late_left_map",
        "muddy_empty_grab_late_right_map",
        "muddy_peek_a_map",
        "muddy_peek_b_map",
    )
    if room4_present:
        map_names += (
            "muddy_ball_charged_left_map",
            "muddy_ball_charged_right_map",
            "room4_ball_sprite_map",
        )
    if room5_present:
        map_names += (
            "room5_enemy_down_a_map",
            "room5_enemy_down_b_map",
            "room5_enemy_up_a_map",
            "room5_enemy_up_b_map",
            "muddy_health_4_map",
            "muddy_health_3_map",
            "muddy_health_2_map",
            "muddy_health_1_map",
            "muddy_health_0_map",
        )
    if room6_present:
        map_names += (
            "room6_enemy_left_a_map",
            "room6_enemy_right_a_map",
            "room6_enemy_left_b_map",
            "room6_enemy_right_b_map",
        )
    for name, mapping in zip(map_names, sprite_maps):
        sections.append(c_array(name, [2, 2] + mapping, 6, "char"))
    sections.append("#endif\n")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text("\n".join(sections))

    if args.preview:
        panels = [render_background(bg_tiles, above_map) for _ in range(9)]
        panels.insert(4, render_background(bg_tiles, underground_map))
        for panel in panels[8:10]:
            for dy in range(2):
                for dx in range(2):
                    tile = bg_tiles[hole_map[dy * 2 + dx]]
                    for y in range(8):
                        for x in range(8):
                            panel.putpixel((80 + dx * 8 + x, 80 + dy * 8 + y),
                                           expand_rgb332(tile[y * 8 + x]))
        overlay_frame(panels[0], frames[0], 64, 76)
        overlay_frame(panels[1], frames[1], 80, 76)
        overlay_frame(panels[2], frames[2], 96, 76)
        overlay_frame(panels[3], frames[3], 112, 76)
        overlay_frame(panels[4], frames[4], 80, 80)
        overlay_frame(panels[5], frames[5], 64, 72)
        overlay_frame(panels[6], frames[7], 80, 72)
        overlay_frame(panels[7], frames[9], 96, 72)
        overlay_frame(panels[8], frames[11], 80, 80)
        overlay_frame(panels[9], frames[12], 80, 80)
        labels = ("idle left", "idle right", "walk left", "walk right", "underground",
                  "empty grab 1", "empty grab 2", "empty grab 3", "peek 1", "peek 2")
        canvas = Image.new("RGB", (800, 320), "white")
        draw = ImageDraw.Draw(canvas)
        for index, (name, image) in enumerate(zip(labels, panels)):
            column = index % 5
            row = index // 5
            canvas.paste(image, (column * 160, row * 160))
            draw.text((column * 160 + 3, row * 160 + 145), name, fill="black")
        args.preview.parent.mkdir(parents=True, exist_ok=True)
        canvas.save(args.preview)

    print(f"generated {len(bg_tiles)} background tiles, {len(sprite_tiles)} sprite tiles, "
          f"above solids={sum(above_solid)}, underground solids={sum(underground_solid)}")


if __name__ == "__main__":
    main()
