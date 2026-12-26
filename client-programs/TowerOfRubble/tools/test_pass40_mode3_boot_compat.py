#!/usr/bin/env python3
"""Regression guard for the Pass 40 Mode 3 boot-timing rollback."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text()
MAKEFILE = (ROOT / "default" / "Makefile").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def main() -> None:
    require("-DVIDEO_MODE=3" in MAKEFILE,
            "build no longer selects Mode 3")
    require("-DMAX_SPRITES=" not in MAKEFILE,
            "custom Mode 3 sprite allocation returned")
    require("-DRAM_TILES_COUNT=31" in MAKEFILE,
            "Mode 3 compatibility rollback reduced RAM tiles")
    require("if(sprite_num >= MAX_SPRITES)" in SOURCE,
            "game-side sprite insertion lost its safety bound")
    require("-DSOUND_MIXER=0" in MAKEFILE,
            "VSYNC mixer changed during video rollback")
    print("PASS: Pass 40 stock Mode 3 sprite layout restored")


if __name__ == "__main__":
    main()
