#!/usr/bin/env python3
"""Static regressions for the warning-clean Tower of Rubble translation unit."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text()
HEADER = (ROOT / "TowerOfRubble.h").read_text()
UZENET = (ROOT / "uzenet.c").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def main() -> None:
    for call in (
        "DrawMapRLE(0,0,(const char *)title_map);",
        "DrawMapRLE(10,6,(const char *)title_b_map);",
        "SetTileTable((const char *)tile_data);",
        "SetSpritesTileBank(0,(const char *)sprite_data);",
    ):
        require(call in SOURCE, f"generated asset pointer is not adapted: {call}")

    for symbol in (
        "tor_text_pad",
        "tor_text_on",
        "tor_text_off",
        "tor_text_uzenet_lobby_rom",
    ):
        require(f"static const char {symbol}[] PROGMEM" in SOURCE,
                f"shared program-memory string is missing: {symbol}")

    for duplicate in (
        'PSTR("PAD")',
        'PSTR("ON")',
        'PSTR("OFF")',
        'PSTR("UZENET LOBBY ROM")',
    ):
        require(duplicate not in SOURCE,
                f"duplicate local PSTR remains: {duplicate}")

    require("UN_FONT_SPECIFICATION_TABLE[] PROGMEM" not in HEADER,
            "unused empty custom-font table remains")
    require("Uzenet_FlashCRC" not in UZENET and
            "return un_remote_pad[player];" in UZENET,
            "compact Uzenet warning cleanup regressed")

    print("PASS: generated asset and repeated PSTR warnings are eliminated")


if __name__ == "__main__":
    main()
