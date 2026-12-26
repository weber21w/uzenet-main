#!/usr/bin/env python3
"""Static regressions for Pass 22 title input and UI corrections."""

from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text()
HEADER = (ROOT / "TowerOfRubble.h").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def main() -> None:
    # Practice player 1 starts one column farther right.
    require("4,5,3,24,3,7,4,23,2," in HEADER,
            "practice player 1 spawn is not column 5")

    # Controller 1 is sampled by TitleScreenUpdate and must not be sampled a
    # second time before edge-triggered gameplay actions are evaluated.
    require("u8 title_p1_sampled = 0;" in SOURCE,
            "title input sample latch is missing")
    require("if(!(title_p1_sampled && p == 0))" in SOURCE,
            "title player 1 is still sampled twice per frame")
    require(re.search(r"void TitleScreenUpdate\(\).*?last_pad\[0\] = pad\[0\];\s*pad\[0\] = ReadJoypad\(0\);",
                      SOURCE, re.S) is not None,
            "title controller sample path changed unexpectedly")

    # Pause menu: blank row below QUIT, then border.
    require("const u8 menu_bottom = (SCREEN_TILES_V/2)+3;" in SOURCE,
            "pause menu lacks the requested lower padding row")
    require("8x6 = 48" in SOURCE,
            "pause scratch-size documentation is stale")

    # Solo high-score entry must have a dedicated screen, clear instructions,
    # and one EEPROM qualification query. Later passes replaced the arrow cursor
    # and AAAAA filler with a blinking character plus real spaces.
    for text in ("HIGH SCORE", "ENTER NAME", "UP DOWN A-Z SPACE",
                 "LEFT RIGHT MOVE", "START SAVE"):
        require(f'PSTR("{text}")' in SOURCE,
                f"high-score prompt missing: {text}")
    require("u8 a_tile = FIRST_ALPHA_TILE + RAM_TILES_COUNT;" in SOURCE,
            "high-score entry is not initialized to A")
    require("vram[name_off] = a_tile;" in SOURCE,
            "high-score entry does not begin at A")
    require("for(u8 i=1; i<5; i++)" in SOURCE,
            "remaining high-score characters are not initialized")
    require(SOURCE.count("HighScore(p,NULL,NULL) == 255") == 1,
            "high-score EEPROM qualification should occur once at state entry")

    # Fixed-width option fields must clear stale third characters when AI is
    # selected after HUM/OFF. TorPrint's spaces do not erase existing tiles.
    require("static void TorPrintFixedField" in SOURCE,
            "fixed-width menu field helper is missing")
    require("TorPrintFixedField(16,15+(i*1),3,s);" in SOURCE,
            "pad type fields do not clear all three characters")
    require('s = PSTR("AI");' in SOURCE,
            "AI label should be two characters after field clear")
    require('PSTR("AI ")' not in SOURCE,
            "trailing spaces cannot clear stale menu tiles")

    print("PASS: Pass 22 title input and UI regressions")


if __name__ == "__main__":
    main()
