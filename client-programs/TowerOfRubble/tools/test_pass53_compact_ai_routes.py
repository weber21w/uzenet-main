#!/usr/bin/env python3
"""Model/static regressions for compact pit and island-edge AI routing."""

from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def choose(left_class: int, right_class: int,
           left_depth: int = 0, right_depth: int = 0) -> str:
    """Mirror the byte-ranked choice used by TorAIChooseHazardEscape."""
    if left_class != right_class:
        return "left" if left_class > right_class else "right"
    if left_depth != right_depth:
        return "left" if left_depth < right_depth else "right"
    return "tie"


def pit_escapable(solid: set[tuple[int, int]], x: int,
                  start_y: int, depth: int) -> bool:
    support_y = start_y + depth
    player_y = support_y - 1
    for side in (x - 1, x + 1):
        walk_out = ((side, player_y) not in solid and
                    (side, support_y) in solid)
        climb_out = ((side, player_y) in solid and
                     (side, player_y - 1) not in solid)
        if walk_out or climb_out:
            return True
    return False


def main() -> None:
    # Route values intentionally fit in a byte and impose the requested order.
    require("#define TOR_AI_ROUTE_NONE\t0" in SOURCE and
            "#define TOR_AI_ROUTE_TRAPPED\t1" in SOURCE and
            "#define TOR_AI_ROUTE_ESCAPABLE\t2" in SOURCE and
            "#define TOR_AI_ROUTE_SUPPORTED\t3" in SOURCE,
            "compact route priority ordering changed")
    require(choose(3, 2) == "left",
            "supported ground must beat an escapable pit")
    require(choose(2, 1) == "left",
            "an escapable pit must beat a trapped pit")
    require(choose(1, 0) == "left",
            "a trapped pit must remain available as a last resort")
    require(choose(2, 2, 2, 1) == "right",
            "equal-class pit routes should prefer the shallower landing")

    # One-deep pits beside an exposed platform wall are escapable; a deeper
    # shaft with solid walls above the landing is not. A lower side corridor is
    # also a valid exit.
    require(pit_escapable({(4, 7), (5, 8)}, 5, 7, 1),
            "one-deep climbable pit was classified as trapped")
    require(not pit_escapable({(4, 8), (4, 7), (5, 9), (6, 8), (6, 7)},
                              5, 7, 2),
            "sealed two-deep shaft was classified as escapable")
    require(pit_escapable({(4, 9), (5, 9)}, 5, 7, 2),
            "lower walk-out corridor was classified as trapped")

    require("static u8 TorAIPitEscapable" in SOURCE and
            "TorAIWallClimbable(x-1,player_y)" in SOURCE and
            "TorAIWallClimbable(x+1,player_y)" in SOURCE,
            "pit classification does not test both climb exits")
    require("TorAIChooseHazardEscape(p,cx,cy,1)" in SOURCE and
            "TorAIChooseHazardEscape(p,cx,cy,0)" in SOURCE and
            "!allow_pits || left_depth == 255" in SOURCE,
            "ordinary danger may incorrectly choose a pit/lava route")
    require("if(!left_safe && !right_safe){" in SOURCE and
            "return BTN_UP;" in SOURCE,
            "boxed-in bots do not deliberately climb out")

    require("#define TOR_AI_EDGE_RUNWAY_TILES\t2" in SOURCE and
            "static u8 TorAIPreferInterior" in SOURCE,
            "two-tile island-edge preference is missing")
    require(SOURCE.count("TorAIPreferInterior(p,") >= 3,
            "edge preference does not cover RUN and committed idle routes")

    # Keep the proven scheduler: one planner per frame, cached intent otherwise.
    require("if(p == start)" in SOURCE and "TorAICachedInput(p)" in SOURCE,
            "compact route work changed the one-bot-per-frame scheduler")
    require("s16 left" not in SOURCE and "s16 right" not in SOURCE,
            "route selection reintroduced wide score temporaries")

    print("PASS: compact AI ranks pits, climbs out, and avoids island edges")


if __name__ == "__main__":
    main()
