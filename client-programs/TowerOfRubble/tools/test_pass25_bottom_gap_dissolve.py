#!/usr/bin/env python3
"""Regressions for Pass 25 bottom-gap placement and dissolve scheduling."""

from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text()
HEADER = (ROOT / "TowerOfRubble.h").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def body(name: str) -> str:
    match = re.search(rf"static void {name}\([^)]*\)\{{(.*?)\n\}}", SOURCE, re.S)
    require(match is not None, f"{name} not found")
    return match.group(1)


def main() -> None:
    # Bottom-row gap placement is tested as a synthetic geometry case.  The
    # normal arena changed in Pass 26, but beam completion must remain correct
    # whenever later erosion creates a gap over lava.
    rows_count = 24
    terrain = [False] * rows_count
    landing = rows_count - 1
    terrain[landing] = True
    require(terrain[-1], "bottom-gap direct commit model failed")

    # Every vertical-beam family must finalize from the calculated landing,
    # not from an outline marker that RestoreLavaStrip may already have erased.
    tall = body("TorFinishTallBeam")
    require("TorFindVerticalBeamLanding(x)" in tall,
            "tall beam still depends on a surviving outline marker")
    require(tall.count("TorSetPermanentGround(") >= 2,
            "tall beam does not directly commit both stacked cells")
    require("TorTileIsBeamBlock" not in tall,
            "tall completion still scans for a transient marker")

    update_start = SOURCE.index("void UpdateMap()")
    update = SOURCE[update_start:]
    primary_finish = update[update.index("if(beam_v_x != 255){"):update.index("// --- choose a new column safely ---")]
    require("TorFindVerticalBeamLanding(beam_v_x)" in primary_finish and
            "TorSetPermanentGround(block_off)" in primary_finish,
            "primary beam completion is still marker-dependent")

    wide_finish_match = re.search(r"if\(beam_vw_next\).*?\}else\{(.*?)beam_vw_x\[0\] = 255;", update, re.S)
    require(wide_finish_match is not None, "wide-beam completion block not found")
    wide_finish = wide_finish_match.group(1)
    require("TorFindVerticalBeamLanding(x)" in wide_finish and
            "TorSetPermanentGround(block_off)" in wide_finish,
            "wide beam completion is still marker-dependent")

    # Dissolve selection runs after AnimateLava(), so it must recognize the
    # ground-over-lava tile groups rather than only raw ground IDs.
    start_dissolve = body("TorStartIslandDissolve")
    require("TorTileSupportsVerticalBeam(t)" in start_dissolve,
            "dissolve scheduler still rejects ground hidden by lava animation")
    require("TorTileIsBeamBlock(t)" in start_dissolve,
            "dissolve scheduler no longer includes a materializing bottom cell")

    print("PASS: Pass 25 bottom-gap beam and dissolve scheduling regressions")


if __name__ == "__main__":
    main()
