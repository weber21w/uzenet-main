#!/usr/bin/env python3
"""Static/geometry regressions for Pass 24 spawns, lava, AI, and beams."""

from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text()
HEADER = (ROOT / "TowerOfRubble.h").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def main() -> None:
    # Requested title-practice spawn adjustments.
    require("4,5,3,24,3,7,4,23,2," in HEADER,
            "practice-map spawn offsets do not match Pass 24")

    # AI may enter a gap only when real terrain exists within the bounded
    # shallow-drop limit introduced by the stronger AI pass.
    require("static u8 TorAIColumnLandingDepth" in SOURCE,
            "AI bounded landing-depth scan is missing")
    require("TOR_AI_MAX_SAFE_DROP_TILES" in SOURCE,
            "AI safe-drop depth is not bounded")
    require("left_depth = left_open ? TorAIColumnLandingDepth" in SOURCE,
            "left hazard escape still accepts an unbounded lava shaft")
    require("right_depth = right_open ? TorAIColumnLandingDepth" in SOURCE,
            "right hazard escape still accepts an unbounded lava shaft")
    require("TOR_AI_ROUTE_ESCAPABLE" in SOURCE and
            "TOR_AI_ROUTE_TRAPPED" in SOURCE and
            "TorAIPitEscapable" in SOURCE,
            "AI hazard fallback does not distinguish escapable/trapped pits")

    # Materializing outlines must never be player-solid.
    solid_match = re.search(r"u8 IsSolidT\(u8 x, u8 y\)\{(.*?)\n\}", SOURCE, re.S)
    require(solid_match is not None, "IsSolidT implementation not found")
    solid_body = solid_match.group(1)
    require("return TorTileIsAnyGround(t);" in solid_body,
            "player collision is not restricted to terrain tiles")
    require("TorTileIsBeamBlock" not in solid_body,
            "materializing beam outlines are still player-solid")

    # Pure lava is not support; only ground composited with lava is support.
    require("FIRST_LAVA_TILE+NUM_LAVA_FRAMES" in SOURCE,
            "ground-over-lava support range is missing")
    require("static u8 TorTileSupportsVerticalBeam" in SOURCE,
            "vertical-beam support classifier is missing")
    require("static u16 TorFindVerticalBeamLanding" in SOURCE,
            "shared vertical-beam landing search is missing")
    require(SOURCE.count("TorFindVerticalBeamLanding(") >= 3,
            "tall and wide beams do not both use the shared landing search")
    require("rather than floating one tile above an empty lava cell" in SOURCE,
            "bottom-row landing fallback is missing")
    require("tor_lava_restore[x] = ground;" in SOURCE,
            "new bottom-row beam blocks will be undone by lava restoration")

    # Model the landing rule: pure lava is transparent to a falling block,
    # while a ground-over-lava tile supports it one row above.
    rows = 24
    pure_lava = 1
    ground_lava = 2
    empty = 0

    def landing(column):
        pos = 0
        for y in range(rows - 1):
            below = pos + 1
            if column[below] == ground_lava:
                return pos
            pos = below
        return pos

    column = [empty] * rows
    column[-1] = pure_lava
    require(landing(column) == rows - 1,
            "pure lava still makes a block float above the bottom row")
    column[-1] = ground_lava
    require(landing(column) == rows - 2,
            "ground under the lava overlay is not supporting the beam")

    # Lava animation must remain visible during round/match result waits.
    require("static void TorWaitWithArenaAnimation" in SOURCE,
            "animated result-screen wait helper is missing")
    require(SOURCE.count("TorWaitWithArenaAnimation(180);") >= 2,
            "round and match victory screens do not both preserve lava")
    require(re.search(r"void MatchVictory\(u8 p\).*?ClearVram\(\);\s*PopulateStars\(\);",
                      SOURCE, re.S) is not None,
            "match-victory backdrop is not rebuilt before lava animation")

    # The always-allocated SRAM restore strip is the sole backing store.
    lava_match = re.search(r"void AnimateLava\(\).*?\{(.*?)\n\}", SOURCE, re.S)
    require(lava_match is not None, "AnimateLava implementation not found")
    lava_body = lava_match.group(1)
    require("tor_lava_restore[i]" in lava_body and
            "SpiRam" not in lava_body,
            "AnimateLava still routes its SRAM restore strip through SPI RAM")

    print("PASS: Pass 24 spawn, lava, AI pit, and beam regressions")


if __name__ == "__main__":
    main()
