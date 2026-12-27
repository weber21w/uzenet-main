#!/usr/bin/env python3
"""Static and behavioral checks for Astrostack's AVR AI optimizations."""
from __future__ import annotations

import argparse
import random
import re
from pathlib import Path

WELL_WIDTH = 6
WELL_HEIGHT = 13
WELL_SIZE = WELL_WIDTH * WELL_HEIGHT


def old_gravity(board: list[int]) -> list[int]:
    well = board.copy()
    while True:
        fell = False
        for off in range(WELL_WIDTH, WELL_SIZE - WELL_WIDTH):
            if well[off] and not well[off + WELL_WIDTH]:
                well[off + WELL_WIDTH] = well[off]
                well[off] = 0
                fell = True
        if not fell:
            return well


def compact_gravity(board: list[int]) -> list[int]:
    well = board.copy()
    for x in range(WELL_WIDTH):
        write = ((WELL_HEIGHT - 1) * WELL_WIDTH) + x
        read = write
        for _ in range(WELL_HEIGHT - 1):
            tile = well[read]
            if tile:
                well[write] = tile
                if write != read:
                    well[read] = 0
                write -= WELL_WIDTH
            read -= WELL_WIDTH
        while write >= WELL_WIDTH:
            well[write] = 0
            write -= WELL_WIDTH
    return well


def require(condition: bool, message: str) -> None:
    if not condition:
        raise SystemExit(f"ERROR: {message}")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("source", type=Path)
    parser.add_argument("header", type=Path)
    parser.add_argument("--trials", type=int, default=10000)
    args = parser.parse_args()

    source = args.source.read_text(encoding="utf-8")
    header = args.header.read_text(encoding="utf-8")

    require(re.search(r"#define\s+MAX_AIS\s+1\b", header) is not None,
            "MAX_AIS must remain 1 for the single CPU-opponent game mode")
    require("ai[1]" not in source, "source still indexes a removed second AI slot")
    require("static void AICompactWell(u8 i)" in source,
            "single-pass AI gravity compactor is missing")
    require("AISimulateGravity" not in source, "dead legacy AI gravity function returned")
    require("AIDrawScores" not in source and "void AIDrawWell" not in source,
            "dead AI debug renderers returned")
    require("ai_base_weights" not in header, "unused AI weight table returned")
    require("stuck_count" not in header, "unused AI stuck counter returned")
    require("AISimulateMove(u8 i, u8 m, u8 n)" not in source + header,
            "unused AISimulateMove next-piece argument returned")
    for name, value in (("EASY", 0), ("NORMAL", 2), ("HARD", 5), ("EXPERT", 8)):
        require(re.search(rf"#define\s+AI_DIFFICULTY_{name}\s+{value}\b", header) is not None,
                f"AI_DIFFICULTY_{name} must remain {value}")
    require("rank = 2 + (GetPrngNumber(0) % (n-2));" in source,
            "EASY no longer selects from the lower half of retained candidates")
    require("ai[i].difficulty == AI_DIFFICULTY_NORMAL && n > 1" in source,
            "NORMAL no longer selects the second-best immediate candidate")
    require("ai[i].difficulty < AI_DIFFICULTY_EXPERT" in source,
            "non-expert tiers unexpectedly regained two-ply refinement")
    require(re.search(r"#define\s+AI_SECONDARY_MOVES\s+8\b", header) is not None,
            "ranked fallback list must retain eight candidates")
    require(re.search(r"#define\s+AI_EXPERT_MOVES\s+\(WELL_WIDTH\*4\)", header) is not None,
            "EXPERT must retain every first-ply placement")
    require(re.search(r"#define\s+AI_DANGER_SECONDARY_MOVES\s+AI_SECONDARY_MOVES\b", header) is not None,
            "danger search must use the compact eight-candidate list")
    require(re.search(r"#define\s+AI_EXPERT_TICKS_PER_FRAME\s+4\b", header) is not None,
            "EXPERT must receive four active-play simulations per frame")
    require(re.search(r"#define\s+AI_EXPERT_COUNTDOWN_TICKS\s+8\b", header) is not None,
            "EXPERT must use the countdown for an eight-simulation opening budget")
    require("while(ai_ticks && ai[i].iteration < AI_EXPERT_MOVES)" in source,
            "first-ply search must consume the complete per-frame AI budget")
    require("const u8 danger_limited" in source and
            "u8 refine_limit = danger_limited ? ai[i].best_n : AI_EXPERT_MOVES;" in source,
            "EXPERT exhaustive/danger-limited refinement split is missing")
    require("u8 m1 = danger_limited ? ai[i].best[ai[i].iteration2] : ai[i].iteration2;" in source,
            "EXPERT exhaustive refinement must index all first-ply placements directly")
    require("ai_pick_top(ai[i].score, AI_EXPERT_MOVES" in source,
            "ranked fallback/danger candidate selector is missing")
    require(source.count("AIRemoveLivePairFromBuffer(i);") == 2,
            "both one-ply and two-ply simulations must remove the live pair")

    rng = random.Random(0xA57A0)
    for trial in range(args.trials):
        board = [rng.randrange(16) if rng.random() < 0.45 else 0
                 for _ in range(WELL_SIZE)]
        if old_gravity(board) != compact_gravity(board):
            raise SystemExit(f"ERROR: gravity equivalence failed on trial {trial}")

    print(
        "Astrostack AI validation passed:\n"
        f"- {args.trials} randomized gravity-equivalence trials\n"
        "- one allocated CPU opponent\n"
        "- legacy AI debug/dead state removed\n"
        "- shared placement/settle path active\n"
        "- Expert exhaustively refines all legal first placements\n"
        "- one-ply and two-ply buffers remove the live falling pair"
    )


if __name__ == "__main__":
    main()
