#!/usr/bin/env python3
"""Static regression for the Pass 42 controlled sprite-pool checkpoint."""

from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text()
MAKEFILE = (ROOT / "default" / "Makefile").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def main() -> None:
    require("-DMAX_SPRITES=8" in MAKEFILE,
            "kernel sprite pool is not capped at the eight-sprite peak")
    require("-DRAM_TILES_COUNT=31" in MAKEFILE,
            "sprite-pool checkpoint reduced the RAM tile budget")
    require("TorSpritePoolSizeCheck" in SOURCE and
            "MAX_SPRITES >= (MAX_PLAYERS+4)" in SOURCE,
            "sprite-pool capacity lacks a compile-time check")

    set_sprite = re.search(
        r"void SetSprite\(u8 x, u8 y, u8 t, u8 f\)\{(.*?)\n\}",
        SOURCE,
        re.S,
    )
    require(set_sprite is not None and
            "if(sprite_num >= MAX_SPRITES)" in set_sprite.group(1),
            "player sprite insertion is not bounded")

    # Later checkpoints may add the scheduler independently, but the large
    # Pass 37 route-scoring block remains isolated.
    require("TorAIRouteScore" not in SOURCE and
            "TorAIChooseHorizontalBeamEscape" not in SOURCE and
            "TorAISupportMargin" not in SOURCE,
            "Pass 37 route-scoring changes leaked into the safe checkpoint")

    print("PASS: Pass 42 controlled sprite-pool checkpoint")


if __name__ == "__main__":
    main()
