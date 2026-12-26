#!/usr/bin/env python3
"""Static regressions for Pass 44 flash recovery."""

from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text()
PATCHES = (ROOT / "data" / "patches.inc").read_text()
MAKEFILE = (ROOT / "default" / "Makefile").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def main() -> None:
    # The networking client remains available for planned expansion.
    require("uzenet.o" in MAKEFILE and "uzenet.o:" in MAKEFILE,
            "Uzenet client object or compile rule was removed")
    require("u8 UzenetGameSetup()" in SOURCE and
            "Bootld_Request(&sd_struct)" in SOURCE,
            "external Uzenet lobby handoff was removed")

    # Keep the optional hardware paths while reducing only presentation code.
    require("SpiRamInit()" in SOURCE and "FS_Init(&sd_struct)" in SOURCE,
            "SD/SPI hardware detection was removed")
    require("TOR_ADPCM_INTRO_BYTES" in SOURCE and
            "TorPrepareTitleCache()" in SOURCE,
            "SPI-RAM intro or title cache was removed")
    require("StartSong(mus_title)" in SOURCE and
            "StartSong(mus_level)" in SOURCE,
            "MIDI fallback was removed")
    require("void debug_pstate" not in SOURCE and
            "void SpiRamDebug" not in SOURCE,
            "obsolete debug code remains")

    # Patch 17 keeps its numeric slot but shares patch 11's identical bytes.
    require("const char patch17[]" not in PATCHES,
            "duplicate patch 17 data remains")
    require("#define patch17 patch11" in PATCHES,
            "patch 17 does not alias patch 11")
    entries = re.findall(r"\{[01], NULL, (patch\d+), 0, 0\}", PATCHES)
    require(len(entries) == 21 and entries[11] == "patch11" and
            entries[17] == "patch17",
            "patch 17 no longer aliases patch 11 at the same numeric slot")

    print("PASS: Pass 44 Uzenet-preserving .uze flash recovery")


if __name__ == "__main__":
    main()
