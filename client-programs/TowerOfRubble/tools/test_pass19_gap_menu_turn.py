#!/usr/bin/env python3
"""Static regressions for Pass 19 gap, pause-menu, and turn-frame fixes."""

from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text()
HEADER = (ROOT / "TowerOfRubble.h").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def main() -> None:
    require("phop_long" not in SOURCE + HEADER,
            "two-tile hop extension must remain removed")
    require("u8 steps" not in SOURCE,
            "horizontal movement must not multiply hop distance")
    require("TorAirTryGrabNearestLedge(p)" in SOURCE and
            SOURCE.count("TorAirTryGrabNearestLedge(p)") >= 2,
            "normal hops must be allowed to grab the far ledge")

    require("#define MENU_BORDER_TILE (FIRST_CHECKER_BEAM_TILE+1)" in HEADER,
            "pause menu must use the named checker border tile")
    require("SetTile(x,y,MENU_BORDER_TILE);" in SOURCE,
            "pause menu still uses a stale literal tile")
    require("SetTile(x,y,20);" not in SOURCE,
            "old title-art tile 20 must not be used as a menu frame")

    # Pass 20 supersedes the partial Pass-19 guard with complete mapping of
    # all five logical flip frames.  At minimum, airborne custom frames 28..31
    # must not be left as direct display frames.
    require("case TOR_FR_2600_28: pframe[p] = FIRST_RUN_SPRITE; break;" in SOURCE,
            "flip frame 28 must use grounded custom artwork")
    require("case TOR_FR_2600_31: pframe[p] = IDLE_SPRITE; break;" in SOURCE,
            "flip frame 31 must return to idle artwork")

    print("PASS: Pass 19 gap/menu/turn regressions")


if __name__ == "__main__":
    main()
