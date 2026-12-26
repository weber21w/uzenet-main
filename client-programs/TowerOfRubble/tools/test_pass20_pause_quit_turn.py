#!/usr/bin/env python3
"""Static regressions for Pass 20 pause box, quit fade, and grounded turn frames."""

from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def main() -> None:
    # Pass 22 expands the pause window to 8x6 = 48 tiles so there is a blank
    # interior row below QUIT while remaining inside the reserved 64-byte tail.
    require("const u8 menu_bottom = (SCREEN_TILES_V/2)+3;" in SOURCE,
            "pause menu must include a blank row below QUIT")
    require(SOURCE.count("for(u8 y=menu_top; y<=menu_bottom; y++)") == 2,
            "draw and restore loops must both cover all six pause rows")
    require("y == menu_top || y == menu_bottom" in SOURCE,
            "pause border must use distinct top and bottom rows")

    # A fade-out return must schedule a matching fade-in after title redraw.
    require("u8 title_needs_fade_in = TOR_BUILD_EX;" in SOURCE,
            "title fade restoration state is missing")
    require(re.search(
        r"if\(InGameMenu\(menu_instigator\)\)\{.*?"
        r"title_needs_fade_in = 1;\s*goto TITLE_TOP;",
        SOURCE,
        re.S,
    ) is not None,
            "QUIT must mark the title for fade-in before leaving the round")
    require(re.search(r"TitleScreenSetup\(\);\s*if\(title_needs_fade_in\)\{\s*FadeIn\(1,0\);",
                      SOURCE) is not None,
            "title redraw must explicitly restore the faded palette")

    # Every logical frame in the verified flip script must map to grounded
    # custom-sheet artwork.  28..31 must never be displayed directly.
    expected = {
        "TOR_FR_2600_32": "IDLE_SPRITE",
        "TOR_FR_2600_28": "FIRST_RUN_SPRITE",
        "TOR_FR_2600_29": "FIRST_RUN_SPRITE+1",
        "TOR_FR_2600_30": "FIRST_RUN_SPRITE",
        "TOR_FR_2600_31": "IDLE_SPRITE",
    }
    for logical, display in expected.items():
        require(f"case {logical}: pframe[p] = {display}; break;" in SOURCE,
                f"missing grounded display mapping for {logical}")

    require("pframe[p] == TOR_FR_2600_32 || pframe[p] == TOR_FR_2600_28" not in SOURCE,
            "obsolete partial flip-frame suppression remains")

    print("PASS: Pass 20 pause/quit/turn regressions")


if __name__ == "__main__":
    main()
