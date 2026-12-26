#!/usr/bin/env python3
"""Static/geometry regressions for Pass 23 AI, title practice, and dissolve."""

from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text()
HEADER = (ROOT / "TowerOfRubble.h").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def main() -> None:
    # AI must explicitly know every active vertical hazard target and evaluate
    # this before ordinary pause/route-hold handling.
    for token in ("beam_v_x", "beam_v_tall_x[i]", "beam_vw_x[i]",
                  "island_dissolve_x[i]"):
        require(token in SOURCE, f"AI hazard map omits {token}")
    require("static u8 TorAIColumnThreatened" in SOURCE,
            "AI hazard-column helper is missing")
    require("static u8 TorAIPlayerInThreatenedColumn" in SOURCE,
            "AI player footprint is not checked against hazard columns")
    require("static u8 TorAIChooseHazardEscape" in SOURCE,
            "AI escape chooser is missing")
    hazard_pos = SOURCE.index("if(TorAIPlayerInThreatenedColumn(p))")
    pause_pos = SOURCE.index(
        "if(TorAIDirection(p) == TOR_AI_DIR_NONE && TorAITimer(p))",
        hazard_pos,
    )
    require(hazard_pos < pause_pos,
            "AI hazard response must override an existing idle pause")
    require("TOR_AI_HAZARD_ESCAPE_FRAMES" in SOURCE,
            "AI does not commit to a beam escape long enough to move")

    # Only enabled human slots should be instantiated in the title arena.
    require("u8 pads_active = 1;" in HEADER,
            "first boot no longer defaults to a human practice player")
    require("static u8 TorTitleHumanMask" in SOURCE,
            "title human-slot filter is missing")
    require("pads_active & (u8)~ptype" in SOURCE,
            "title filter does not exclude AI slots")
    title_setup = SOURCE[SOURCE.index("void TitleScreenSetup(){"):
                         SOURCE.index("static void TorBeginConfiguredGame", SOURCE.index("void TitleScreenSetup(){"))]
    order = [
        "TorPrepareTitlePracticePlayers();",
        "LoadMap(practice_map);",
        "TorApplyTitlePracticePlayers();",
        "TorDrawTitleMap();",
        "TorStartTitleMusic();",
    ]
    pos = [title_setup.index(token) for token in order]
    require(pos == sorted(pos),
            "title setup no longer loads practice map, filters players, draws title, then starts music")

    # Dissolve frames must progress forward 0..4, continue updating tiles that
    # are already in a dissolve frame, and survive the lava overlay path.
    require("static u8 TorDissolveGroundBase" in SOURCE,
            "dissolve base decoder is missing")
    require("FIRST_GROUND_DISSOLVE_TILE" in SOURCE and
            "NUM_GROUND_DISSOLVE_FRAMES" in SOURCE,
            "existing dissolve tiles are not decoded for subsequent frames")
    require("FIRST_LAVA_TILE+NUM_LAVA_FRAMES" in SOURCE,
            "bottom-row ground-over-lava tiles are not decoded")
    require("u16 elapsed = (NUM_GROUND_DISSOLVE_FRAMES*64U)-animation_left;" in SOURCE,
            "dissolve frame progression is not elapsed-time based")
    require("tor_lava_restore[x] = 255;" in SOURCE,
            "bottom-row erase can still be undone by RestoreLavaStrip")
    require("else if(TorTileIsAnyGround(t))" in SOURCE,
            "AnimateLava still hides dissolve ground on the bottom row")

    total = 5 * 64
    screen_h = 24
    observed = []
    # Model each animation update after the counter decrement.
    for counter in range(total + screen_h - 1, screen_h, -1):
        animation_left = counter - screen_h
        elapsed = total - animation_left
        frame = min(4, elapsed >> 6)
        observed.append(frame)
    require(observed[0] == 0 and observed[-1] == 4,
            "dissolve animation does not run from first to final frame")
    require(set(observed) == {0, 1, 2, 3, 4},
            "not all five dissolve frames are reachable")

    print("PASS: Pass 23 AI hazard, title practice, and dissolve regressions")


if __name__ == "__main__":
    main()
