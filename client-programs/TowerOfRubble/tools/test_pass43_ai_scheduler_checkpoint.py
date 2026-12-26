#!/usr/bin/env python3
"""Static regression for the Pass 43 isolated AI scheduler."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text()


def require(condition: bool, message: str) -> None:
    if not condition:
        raise AssertionError(message)


def source_between(start: str, end: str) -> str:
    start_offset = SOURCE.find(start)
    end_offset = SOURCE.find(end, start_offset + len(start))
    require(start_offset >= 0 and end_offset > start_offset,
            f"source range {start!r}..{end!r} is missing")
    return SOURCE[start_offset:end_offset]


def main() -> None:
    cached = source_between(
        "static u8 TorAICachedInput(u8 p){",
        "// Atari 2600 Tower Of Rubble player action scripts",
    )
    require("TorAIDirection(p)" in cached and
            "TorAITimer(p)" in cached,
            "unselected bots do not preserve committed input")

    update = source_between(
        "u8 UpdatePlayers(){",
        "void LoadMap(const u8 *map){",
    )
    require("if(p == start)" in update and
            "TorAICachedInput(p)" in update,
            "UpdatePlayers does not limit full planning to one bot")
    require("TorAIAdvanceTimer(p);" in update,
            "bot timers do not advance independently of planning")

    ai_think = source_between(
        "u8 AIThink(u8 p){",
        "static u8 TorAICachedInput(u8 p){",
    )
    require("TorAIAdvanceTimer(p)" not in ai_think,
            "AIThink still advances timers only on planning turns")

    require("TorAIRouteScore" not in SOURCE and
            "TorAIChooseHorizontalBeamEscape" not in SOURCE and
            "TorAISupportMargin" not in SOURCE,
            "Pass 37 route-scoring code leaked into the scheduler checkpoint")

    print("PASS: isolated AI scheduler checkpoint")


if __name__ == "__main__":
    main()
