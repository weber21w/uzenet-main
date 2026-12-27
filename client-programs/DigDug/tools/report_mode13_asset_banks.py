#!/usr/bin/env python3
"""Report Dig Dug's Mode 13 background, sprite-bank and RAM-tile budgets."""
from __future__ import annotations

import argparse
import re
from pathlib import Path
from typing import Dict

TILE_BYTES = 32
MAX_MODE13_RAM_TILES = 90


def macro(text: str, name: str) -> int:
    match = re.search(rf"#define\s+{re.escape(name)}\s+(\d+)u?", text)
    if not match:
        raise RuntimeError(f"missing {name}")
    return int(match.group(1))


def make_define(text: str, name: str) -> int:
    matches = re.findall(rf"-D{re.escape(name)}=(\d+)", text)
    if not matches:
        raise RuntimeError(f"missing -D{name}=... in Makefile")
    if len(set(matches)) != 1:
        raise RuntimeError(f"conflicting -D{name} values: {matches}")
    return int(matches[0])


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--project", type=Path, required=True)
    args = parser.parse_args()

    project = args.project.resolve()
    inc_text = (project / "data/graphics/graphics.inc").read_text(
        encoding="utf-8", errors="replace"
    )
    make_text = (project / "default/Makefile").read_text(
        encoding="utf-8", errors="replace"
    )

    background_capacity = macro(inc_text, "MODE13_BACKGROUND_ROM_TILES_PER_BANK")
    sprite_capacity = macro(inc_text, "MODE13_SPRITE_TILES_PER_BANK")
    tables: Dict[str, int] = {
        "Uzebox logo": macro(inc_text, "ULOGO_TILE_COUNT"),
        "Title/high-score": macro(inc_text, "TITLE_TILE_COUNT"),
        "Gameplay": macro(inc_text, "GAME_TILE_COUNT"),
    }
    sprite_tiles = macro(inc_text, "SPRITE_TILE_COUNT")
    bonus_tiles = macro(inc_text, "BONUS_SPRITE_TILE_COUNT")
    ram_tiles = make_define(make_text, "RAM_TILES_COUNT")
    sprite_ram_tiles = make_define(make_text, "SPRITE_RAM_TILES_COUNT")
    if not 53 <= sprite_ram_tiles <= ram_tiles - 2:
        raise RuntimeError("Sprite compositor must preserve capacity and reserve two scratch tiles")

    for name, count in tables.items():
        if count > background_capacity:
            raise RuntimeError(
                f"{name} table has {count} tiles, over the {background_capacity}-tile bank limit"
            )
    if max(sprite_tiles,bonus_tiles) > sprite_capacity:
        raise RuntimeError(
            f"sprite bank exceeds the {sprite_capacity}-tile limit"
        )
    if ram_tiles & 7:
        raise RuntimeError(
            f"RAM_TILES_COUNT={ram_tiles}, but Mode 13 requires a multiple of 8"
        )
    if ram_tiles > MAX_MODE13_RAM_TILES:
        raise RuntimeError(
            f"RAM_TILES_COUNT={ram_tiles}, over Mode 13's {MAX_MODE13_RAM_TILES}-tile maximum"
        )

    background_total = sum(tables.values())
    total = background_total + sprite_tiles + bonus_tiles
    print("Dig Dug Mode 13 asset-bank report: PASS")
    print(f"  active background ROM capacity: {background_capacity} tiles")
    for name, count in tables.items():
        print(f"  background table - {name}: {count}/{background_capacity} tiles")
    print(f"  background tiles stored across tables: {background_total}")
    print(f"  sprite bank 0: {sprite_tiles}/{sprite_capacity} tiles")
    print(f"  sprite bank 1: bonus vegetables, {bonus_tiles}/{sprite_capacity} tiles")
    print("  sprite banks 2-3: available for future expansion")
    print(f"  RAM tiles: {ram_tiles}/{MAX_MODE13_RAM_TILES} ({ram_tiles*TILE_BYTES} bytes)")
    print(f"  compositor: {sprite_ram_tiles} tiles; persistent scratch: {ram_tiles-sprite_ram_tiles} tiles")
    print(f"  total stored tile images: {total} ({total*TILE_BYTES} bytes before alignment)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
