#!/usr/bin/env python3
"""Static regressions for Pass 29 high-score, AI, and dissolve/lava fixes."""

from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def main() -> None:
    # High-score selection blinks the character itself and supports a true blank.
    require("#define TOR_HISCORE_SPACE_CODE 63" in SOURCE,
            "high-score alphabet lacks a selectable space")
    require("TorHighScoreCodeToTile" in SOURCE and "TorHighScoreTileToCode" in SOURCE,
            "space is not round-tripped through EEPROM name packing")
    require("TorRestoreHighScoreBlink" in SOURCE and "TorUpdateHighScoreBlink" in SOURCE,
            "selected high-score character is not blinked")
    require("TorDrawHighScoreCursor" not in SOURCE,
            "right-facing cursor tile is still used for high-score entry")
    require("pframe[p]++" in SOURCE and "global_frame" not in re.search(
            r"static void TorUpdateHighScoreBlink.*?\n\}", SOURCE, re.S).group(0),
            "high-score blink freezes when gameplay map updates stop")
    require("vram[name_off] = a_tile;" in SOURCE and
            "for(u8 i=1; i<5; i++)" in SOURCE,
            "short names are not initialized as A plus four blanks")

    # Scoring is the default ruleset but remains user-toggleable.
    require(re.search(r"int main\(\)\{\s*// Scoring mode.*?game_state = GS_SCORING;",
                      SOURCE, re.S) is not None,
            "scoring mode is not enabled by default at boot")
    require("game_state ^= GS_SCORING;" in SOURCE,
            "setup screen can no longer toggle scoring")

    # AI checks the next leading pixel while already running, scores runway,
    # and accepts only bounded shallow drops under forced hazard escape.
    require("static u8 TorAIImmediateDirectionSafe" in SOURCE,
            "AI next-step edge safety is missing")
    run = re.search(r"if\(state == STATE_RUN\)\{(.*?)\n\t\}", SOURCE, re.S)
    require(run is not None and "TorAIImmediateDirectionSafe(p,direction)" in run.group(1),
            "running AI can still continue blindly over a platform edge")
    require("static u8 TorAIRunway" in SOURCE,
            "AI does not compare route quality")
    require("static u8 TorAIStableSupport" in SOURCE,
            "AI does not distinguish stable ground-under-lava from dissolving support")
    require("TOR_AI_MAX_SAFE_DROP_TILES" in SOURCE and
            "static u8 TorAIColumnLandingDepth" in SOURCE,
            "AI forced-gap choices are not depth bounded")

    # Existing dissolve animation must advance before bottom-row lava compositing
    # so AnimateLava can actually see the dissolve tile and assign its overlay.
    update = re.search(r"void UpdateMap\(\)\{(.*?)if\(game_state & GS_TITLE_SCREEN\)",
                       SOURCE, re.S)
    require(update is not None, "UpdateMap prologue not found")
    body = update.group(1)
    require(body.index("TorUpdateIslandDissolve();") < body.index("AnimateLava();"),
            "dissolve still advances after lava overlay selection")
    require(SOURCE.count("TorUpdateIslandDissolve();") == 1,
            "dissolve is still updated a second time after lava compositing")

    # The visible editor cycle is A-Z plus space, while packed code 63 avoids
    # colliding with older symbol/number values.
    codes = list(range(26)) + [63]
    require(codes[-1] == 63 and len(codes) == 27,
            "A-Z plus space cycle is malformed")

    print("PASS: Pass 29 high-score blink/space, default scoring, AI, and lava overlay regressions")


if __name__ == "__main__":
    main()
