#!/usr/bin/env python3
"""Check the extended atlas, packed room maps, objects and moving sprites."""
import json
from pathlib import Path
from pack_screen_maps import unpack
from validate_compact_tile_banks import parse_arrays

ROOT = Path(__file__).resolve().parents[1]


def main():
    room = parse_arrays(ROOT / "data/room9_assets.inc")
    report = json.loads((ROOT / "data/room9_assets.json").read_text())
    base = parse_arrays(ROOT / "data/compact_tile_banks.inc")["level1_room_tiles"]
    atlas = room["room9_shared_tiles"]
    assert atlas[:len(base)] == base, "existing room tile IDs changed"
    assert len(atlas) % 64 == 0 and len(atlas) // 64 <= 220
    assert len(atlas) // 64 == report["background_tiles"]
    for key, reference in (("room9_map", "surface"), ("room9_underground_map", "underground")):
        tiles = unpack(room[key], 360)
        assert tiles == report[reference], f"{key} no longer matches the extracted map"
        assert max(tiles) < len(atlas) // 64
    for key in ("room9_solid", "room9_underground_solid"):
        assert len(room[key]) == 90 and set(room[key]) <= {0, 1}
    assert room["room9_ball_start_cells"] == [v for xy in report["objects"] for v in xy]
    assert len(report["objects"]) == 6 and len(set(map(tuple, report["objects"]))) == 6
    sprites = room["room9_sprite_tiles"]
    old = parse_arrays(ROOT / "data/first_room_assets.inc")["muddy_sprite_tiles"]
    assert sprites[:len(old)] == old and len(sprites) == len(old) + 256
    assert room["room9_cabbage_sprite_map"] == [2, 2] + list(range(len(old)//64, len(old)//64+4))
    print(f"PASS room 1-9: {len(atlas)//64}/220 tiles, original atlas/sprites preserved, two packed maps, six objects")


if __name__ == "__main__":
    main()
