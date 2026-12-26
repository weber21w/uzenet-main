#!/usr/bin/env python3
"""Regressions for Pass 57 UzeNet diagnostics and warning cleanup."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text()
CLIENT = (ROOT / "uzenet.c").read_text()
HEADER = (ROOT / "uzenet.h").read_text()
MAKEFILE = (ROOT / "default" / "Makefile").read_text()
STATUS = (ROOT / "BUILD_STATUS.md").read_text()
DOC = (ROOT / "docs" / "UzenetCompactProtocol.md").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def main() -> None:
    for literal in (
        'PSTR("UZENET")',
        'PSTR("SCORING")',
        'PSTR("MATCH")',
        'PSTR("GHOSTS")',
        'PSTR("BACK TO TITLE")',
    ):
        require(literal not in SOURCE, f"warning-prone {literal} remains")

    require("tor_text_uzenet[] PROGMEM" in SOURCE and
            "tor_text_scoring[] PROGMEM" in SOURCE and
            "tor_text_back_to_title[] PROGMEM" in SOURCE,
            "menu labels were not moved to named PROGMEM constants")

    require("UN_ERROR_NO_ROOM = 5" in HEADER and
            "UN_FLAG_JOIN_ANY_PENDING" in CLIENT and
            "uzenet_error = UN_ERROR_NO_ROOM;" in CLIENT,
            "JOIN ANY rejection is not surfaced as a distinct client error")

    require("TorShowUzenetStatus" in SOURCE and
            "tor_text_error_num" in SOURCE and
            "TorPrintInt(10,21,uzenet_error);" in SOURCE and
            "TorPrintInt(20,21,uzenet_step);" in SOURCE,
            "UzeNet failures do not show error and step diagnostics")

    require("all: base ex" in MAKEFILE and
            "GAME = TOWRUB" in MAKEFILE and
            "GAME = TOWRUBEX" in MAKEFILE,
            "default make no longer builds both base and EX ROMs")

    require("Pass 57 UzeNet diagnostics" in STATUS and
            "JOIN ANY" in DOC and "ERROR 5" in DOC,
            "Pass 57 diagnostics are not documented")

    print("PASS: UzeNet JOIN ANY diagnostics and PSTR warning cleanup")


if __name__ == "__main__":
    main()
