#!/usr/bin/env python3
"""Static regressions for Pass 45 lava, EEPROM, and intro corrections."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text()
HEADER = (ROOT / "TowerOfRubble.h").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def main() -> None:
    # The 30-byte SRAM array exists in every hardware mode, so all lava
    # restoration must use it directly.
    require("static u8 tor_lava_restore[SCREEN_TILES_H];" in SOURCE,
            "SRAM lava restore strip is missing")
    require("TorLavaRestore" not in SOURCE and
            "SPIROFF_LAVA_RESTORE" not in HEADER,
            "obsolete SPI-RAM lava restore path remains")
    require(SOURCE.count("tor_lava_restore[i]") >= 7 and
            "tor_lava_restore[x] = ground;" in SOURCE and
            "tor_lava_restore[x] = 255;" in SOURCE,
            "lava restore call sites do not use SRAM directly")

    # Trust a registered block, but initialize an unregistered block from the
    # built-in table.
    require("if(EepromReadBlock(ebs->id, ebs))" in SOURCE and
            "TorHighScoreLoadDefaults(ebs);" in SOURCE and
            "(void)EepromWriteBlock(ebs);" in SOURCE,
            "missing EEPROM block does not install and register defaults")
    require("TorHighScoreDataValid" not in SOURCE,
            "redundant registered-block validation remains")

    # Pass 44's presentation change is fully reverted.
    require("const char ub_string[] PROGMEM" in SOURCE and
            "ORIGINAL VERSION a_`f" in SOURCE and
            "THANKS FOR THE INTEREST" in SOURCE and
            "for(u8 y=0;y<12;y++)" in SOURCE,
            "original falling-logo and extended-credits intro was not restored")

    print("PASS: Pass 45 SRAM lava, lean EEPROM, original intro")


if __name__ == "__main__":
    main()
