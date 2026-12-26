#!/usr/bin/env python3
"""Regressions for gap recovery and high-score EEPROM/blank-tile handling."""

from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text(encoding="utf-8")
HEADER = (ROOT / "TowerOfRubble.h").read_text(encoding="utf-8")
PATCHES = (ROOT / "data" / "patches.inc").read_text(encoding="utf-8")


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def default_eeprom_bytes() -> list[int]:
    match = re.search(
        r"default_eeprom_data\[\]\s+PROGMEM\s*=\s*\{(.*?)\};",
        HEADER,
        re.S,
    )
    require(match is not None, "default EEPROM table is missing")
    values: list[int] = []
    for line in match.group(1).splitlines():
        line = line.split("//", 1)[0]
        values.extend(int(value) for value in re.findall(r"\b\d+\b", line))
    return values


def decode_name(slot: list[int]) -> list[int]:
    codes = [value & 0x3F for value in slot[:4]]
    fifth = 0
    for index, value in enumerate(slot[:4]):
        fifth |= ((value >> 6) & 3) << (index * 2)
    codes.append(fifth & 0x3F)
    return codes


def valid_table(data: list[int], expected_id: bool = True) -> bool:
    if not expected_id or len(data) != 30:
        return False
    previous = 0xFFFF
    for offset in range(0, 30, 6):
        slot = data[offset:offset + 6]
        if slot == [0xFF] * 6:
            return False
        for code in decode_name(slot):
            if code > 39 and code != 63:
                return False
        score = (slot[4] << 8) | slot[5]
        if score > previous:
            return False
        previous = score
    return True


def internal_gaps(cells: list[bool]) -> list[tuple[int, int]]:
    gaps: list[tuple[int, int]] = []
    x = 1
    while x < len(cells) - 1:
        if cells[x]:
            x += 1
            continue
        start = x
        while x < len(cells) - 1 and not cells[x]:
            x += 1
        width = x - start
        if start > 1 and x < len(cells) - 1 and cells[start - 1] and cells[x]:
            gaps.append((start, width))
    return gaps


def fill_widest_gap(cells: list[bool]) -> int | None:
    gaps = [gap for gap in internal_gaps(cells) if gap[1] >= 3]
    if not gaps:
        return None
    start, width = max(gaps, key=lambda gap: gap[1])
    midpoint = start + ((width - 1) >> 1)
    cells[midpoint] = True
    return midpoint


def main() -> None:
    # Supplied patch revision: both level timbres and the longer menu-adjust
    # envelope must remain intact.
    require("0, PC_WAVE, 5,//3" in PATCHES, "revised level patch 0 is missing")
    require("0, PC_WAVE, 4,//2" in PATCHES and
            "0, PC_ENV_VOL, 210" in PATCHES,
            "revised level patch 2 is missing")
    require("0, PC_TREMOLO_RATE, 121" in PATCHES and
            "0, PC_TREMOLO_LEVEL, 190" in PATCHES and
            "10, PATCH_END" in PATCHES,
            "revised menu-adjust patch is missing")

    # Every fourth primary drop can seed the midpoint of a gap which exceeds
    # the two-tile hang-jump limit.
    require("#define TOR_GAP_FILL_MIN_WIDTH\t3" in HEADER,
            "long-gap threshold is not three tiles")
    require("#define TOR_GAP_FILL_PERIOD_DROPS\t4" in HEADER,
            "gap repair is not on the intended four-drop cadence")
    require("static u8 TorChooseLongGapColumn" in SOURCE,
            "long-gap chooser is missing")
    require("TorBottomCellSupportsPath(start-1)" in SOURCE and
            "TorBottomCellSupportsPath(x)" in SOURCE,
            "outside margins can be mistaken for internal escape gaps")
    require("best_start+((best_width-1)>>1)" in SOURCE,
            "gap repair does not split the widest gap near its midpoint")
    require("!TorColumnBusy(middle)" in SOURCE,
            "gap repair can collide with another active drop")
    require(re.search(
        r"if\(beam_drop_count &&\s*"
        r"\(beam_drop_count % TOR_GAP_FILL_PERIOD_DROPS\) == 0\).*?"
        r"TorChooseLongGapColumn\(&gap_width\).*?"
        r"while\(new_x == 255 && attempts--\)",
        SOURCE,
        re.S,
    ) is not None, "gap repair is not attempted before vertical island growth")

    # Repeated midpoint seeds must reduce every bounded gap to reachable spans.
    for width in range(3, 13):
        cells = [False] * (width + 6)
        cells[2] = True
        cells[3 + width] = True
        fills = 0
        while fill_widest_gap(cells) is not None:
            fills += 1
            require(fills <= width, "gap repair model did not converge")
        require(all(gap_width <= 2 for _, gap_width in internal_gaps(cells)),
                f"{width}-tile gap remained unjumpable")

    # Defaults remain valid and are installed when the block is not registered.
    # Registered blocks are trusted because this game is their sole writer.
    defaults = default_eeprom_bytes()
    require(len(defaults) == 30, "default EEPROM payload is not 30 bytes")
    require(valid_table(defaults), "corrected default EEPROM table is invalid")
    names: list[str] = []
    for offset in range(0, 30, 6):
        codes = decode_name(defaults[offset:offset + 6])
        require(all(code < 26 for code in codes),
                "default name contains a non-alphabet font code")
        names.append("".join(chr(ord("A") + code) for code in codes))
    require(names == ["DBOID", "ALECB", "JBATN", "TYMDK", "DTADR"],
            "default high-score names changed unexpectedly")
    require("if(EepromReadBlock(ebs->id, ebs))" in SOURCE,
            "missing EEPROM blocks do not install defaults")
    require("TorHighScoreDataValid" not in SOURCE,
            "registered high-score blocks still pay for redundant validation")
    require("(void)EepromWriteBlock(ebs);" in SOURCE,
            "default display still depends on a successful EEPROM repair write")

    # In Mode 3, ROM tile zero is addressed as RAM_TILES_COUNT in VRAM.
    require("#define TOR_HISCORE_BLANK_TILE RAM_TILES_COUNT" in SOURCE,
            "high-score space is not the Mode 3 blank ROM tile")
    require("TOR_HISCORE_BLANK_TILE : (u8)(base+code)" in SOURCE,
            "decoded EEPROM spaces do not use the blank ROM tile")
    require("vram[name_off+i] = TOR_HISCORE_BLANK_TILE;" in SOURCE,
            "new high-score entries still initialize spaces as RAM tile zero")
    require("vram[name_off+px[p]] = TOR_HISCORE_BLANK_TILE;" in SOURCE,
            "high-score blinking still reveals RAM tile zero")

    print("PASS: supplied patches, long-gap escape seeding, and robust high scores")


if __name__ == "__main__":
    main()
