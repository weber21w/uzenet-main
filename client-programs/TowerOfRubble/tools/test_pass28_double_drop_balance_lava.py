#!/usr/bin/env python3
"""Static regressions for Pass 28 double-drop cadence and dissolve/lava layering."""

from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text()
HEADER = (ROOT / "TowerOfRubble.h").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def literal_define(name: str) -> int:
    match = re.search(rf"#define\s+{name}\s+(\d+)", HEADER)
    if match is None:
        raise AssertionError(f"literal define {name} not found")
    return int(match.group(1))


def main() -> None:
    gap = literal_define("TOR_DOUBLE_DROP_SINGLE_GAP")
    tall_first = literal_define("TOR_TALL_FIRST_DROP")
    wide_first = literal_define("TOR_WIDE_FIRST_DROP")

    require(gap == 7, "double-drop families must leave seven single drops between events")
    require("#define TOR_DOUBLE_DROP_PERIOD\t(TOR_DOUBLE_DROP_SINGLE_GAP+1)" in HEADER,
            "double-drop period is not expressed as the seven-drop gap plus the event drop")
    require("#define TOR_TALL_REPEAT_DROPS\tTOR_DOUBLE_DROP_PERIOD" in HEADER,
            "tall drops do not use the shared C64-observed period")
    require("#define TOR_WIDE_REPEAT_DROPS\tTOR_DOUBLE_DROP_PERIOD" in HEADER,
            "wide drops do not use the shared C64-observed period")

    period = gap + 1
    tall = list(range(tall_first, 49, period))
    wide = list(range(wide_first, 52, period))
    require(all(b - a - 1 == 7 for a, b in zip(tall, tall[1:])),
            "tall schedule does not contain seven primary singles between events")
    require(all(b - a - 1 == 7 for a, b in zip(wide, wide[1:])),
            "wide schedule does not contain seven primary singles between events")

    require("((beam_drop_count-TOR_TALL_FIRST_DROP) % TOR_TALL_REPEAT_DROPS) == 0" in SOURCE,
            "tall recurring scheduler is missing")
    require("TorStartTallBeam(event % 3);" in SOURCE,
            "tall events are not rotating through the existing beam slots")
    require("((beam_drop_count-TOR_WIDE_FIRST_DROP) % TOR_WIDE_REPEAT_DROPS) == 0" in SOURCE,
            "wide recurring scheduler is missing")
    require("TOR_WIDE_SECOND_DROP" not in HEADER and "TOR_WIDE_SECOND_DROP" not in SOURCE,
            "obsolete irregular wide-drop second start remains")

    # Dissolve cadence remains the previously confirmed schedule.
    require(literal_define("TOR_DISSOLVE_FIRST_DROP") == 11,
            "dissolve first event changed unexpectedly")
    require(literal_define("TOR_DISSOLVE_REPEAT_DROPS") == 10,
            "dissolve repeat cadence changed unexpectedly")

    # Bottom-row dissolve art must be combined with the supplied transparent
    # lava sprite frames, not left as a dry rectangular tile in the lava strip.
    animate = re.search(r"void AnimateLava\(\).*?\{(.*?)\n\}", SOURCE, re.S)
    require(animate is not None, "AnimateLava implementation not found")
    body = animate.group(1)
    require("FIRST_GROUND_DISSOLVE_TILE" in body and "LAST_GROUND_DISSOLVE_TILE" in body,
            "AnimateLava does not identify dissolve tiles separately")
    require("FIRST_LAVA_SPRITE+lava_timer" in body,
            "dissolve tiles are not layered with the lava sprite animation")
    require("dissolve_lava_sprites < 4" in body,
            "dissolve lava overlays are not bounded to the four selected columns")
    require("sprites[sprite_num+i].flags = SPRITE_OFF" in body,
            "fixed overlay sprite slots are not cleared before reuse")

    print("PASS: Pass 28 double-drop cadence, terrain balance, and dissolve-lava regressions")


if __name__ == "__main__":
    main()
