#!/usr/bin/env python3
"""Static/model regressions for Pass 37 AI escape ranking and scheduling."""

from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def support_margin(column: int, supported: set[int], limit: int = 2) -> int:
    if column not in supported:
        return 0
    left = right = 0
    for step in range(1, limit + 1):
        if column - step not in supported:
            break
        left += 1
    for step in range(1, limit + 1):
        if column + step not in supported:
            break
        right += 1
    return min(left, right)


def planner_sequence(active: list[bool], turns: int) -> list[int]:
    cursor = 0
    result = []
    for _ in range(turns):
        for step in range(len(active)):
            player = (cursor + step) % len(active)
            if active[player]:
                result.append(player)
                cursor = (player + 1) % len(active)
                break
    return result


def main() -> None:
    # The route class is the dominant score field. A supported destination must
    # beat any pit, while an escapable pit must beat a trapping pit.
    route_values = {
        "none": 0,
        "trapped": 1 << 8,
        "escapable": 2 << 8,
        "safe": 3 << 8,
    }
    require(route_values["safe"] > route_values["escapable"] >
            route_values["trapped"] > route_values["none"],
            "route class priority does not match the survival policy")
    require("((u16)TOR_AI_ROUTE_SAFE<<8)" in SOURCE,
            "safe route class is not dominant in the route score")
    require("((u16)TOR_AI_ROUTE_ESCAPABLE_PIT<<8)" in SOURCE,
            "escapable pits are not separately ranked")
    require("((u16)TOR_AI_ROUTE_TRAPPED_PIT<<8)" in SOURCE,
            "trapping pits are not separately ranked")
    require("TorAIPitEscapeOptions" in SOURCE,
            "pit exits are not inspected before choosing an escape")

    # On a five-tile island the outer two tiles on each side are penalized,
    # leaving only the middle tile at the full two-tile margin.
    island = set(range(7, 12))
    require([support_margin(x, island) for x in range(7, 12)] ==
            [0, 1, 2, 1, 0],
            "two-tile island-edge preference geometry is incorrect")
    require("TorAIImmediateDirectionPreferred" in SOURCE,
            "ordinary movement does not distinguish island interior")
    require("if(left_safe || right_safe)" in SOURCE,
            "edge avoidance became a hard ban instead of a preference")

    # Horizontal beams need a vertical displacement. The planner must reject a
    # depth-zero sideways walk and seek a bounded adjacent drop.
    require("static u8 TorAIPlayerInHorizontalBeamRow" in SOURCE,
            "horizontal beam/player intersection check is missing")
    require("static u16 TorAIHorizontalDropScore" in SOURCE,
            "horizontal beam drop scoring is missing")
    require("return TorAIRouteScore(p,cx,cy,direction,1);" in SOURCE,
            "horizontal escape does not require a row-changing drop")
    horizontal_pos = SOURCE.index("if(TorAIPlayerInHorizontalBeamRow(p)")
    vertical_pos = SOURCE.index("if(TorAIPlayerInThreatenedColumn(p))")
    require(horizontal_pos < vertical_pos,
            "horizontal beam escape is not an early planner override")

    # One active AI receives the planner slot each frame, round-robin. Every AI
    # still receives cached movement input and real-time timer advancement.
    require(planner_sequence([True, True, True, True], 8) ==
            [0, 1, 2, 3, 0, 1, 2, 3],
            "round-robin model does not alternate four bots")
    require(planner_sequence([False, True, False, True], 6) ==
            [1, 3, 1, 3, 1, 3],
            "round-robin model does not skip inactive players")
    require("static u8 TorAISelectPlanner" in SOURCE,
            "single-planner selector is missing")
    require("static u8 TorAICachedInput" in SOURCE,
            "unselected bots do not retain lightweight movement input")
    require("static void TorAIAdvanceTimers" in SOURCE,
            "AI timers are not advanced independently of planning")

    update = re.search(r"u8 UpdatePlayers\(\)\{(.*?)\n\}", SOURCE, re.S)
    require(update is not None, "UpdatePlayers implementation not found")
    update_body = update.group(1)
    require(update_body.count("AIThink(p)") == 1,
            "UpdatePlayers can invoke more than one planner path")
    require("if(p == ai_planner)" in update_body,
            "AIThink is not gated by the one-player planner slot")
    require("pad[p] = TorAICachedInput(p);" in update_body,
            "non-planning bots lose their cached movement input")

    think = re.search(r"u8 AIThink\(u8 p\)\{(.*?)\n\}", SOURCE, re.S)
    require(think is not None, "AIThink implementation not found")
    require("tor_ai_hold_frames[p]--" not in think.group(1) and
            "tor_ai_pause_frames[p]--" not in think.group(1),
            "per-frame timers still depend on a bot receiving the planner slot")

    print("PASS: Pass 37 AI escape ranking and round-robin planner")


if __name__ == "__main__":
    main()
