#!/usr/bin/env python3
"""Source-contract and geometry checks for iteration 34 ghost reappearance."""
from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
HEADER = (ROOT / "dd_defines.h").read_text()
SOURCE = (ROOT / "digdug.c").read_text()


def define_int(name: str) -> int:
    match = re.search(rf"^#define\s+{name}\s+([0-9]+)u?\b", HEADER, re.MULTILINE)
    if not match:
        raise AssertionError(f"missing integer define {name}")
    return int(match.group(1))


ENTERING = define_int("GHOST_PHASE_ENTERING")
IN_DIRT = define_int("GHOST_PHASE_IN_DIRT")
DIRT = 1
BLOCKED = 2

assert (ENTERING, IN_DIRT) == (1, 2)
assert "static uint8_t GetEnemyFootprintTerrain(uint8_t e)" in SOURCE
assert "static void UpdateGhostRematerialization(uint8_t e)" in SOURCE
assert "e_frame[e] = GHOST_PHASE_ENTERING;" in SOURCE
assert "e_frame[e] = GHOST_PHASE_IN_DIRT;" in SOURCE
assert "e_frame[e] < 64" not in SOURCE
assert "e_frame[e] = 96" not in SOURCE
assert "UpdateGhostRematerialization(e);" in SOURCE
assert "uint8_t x = e_x[e];" in SOURCE
assert "uint8_t y = e_y[e];" in SOURCE
assert "if(x > (MAP_WIDTH*2u*TILE_WIDTH)-16u ||" in SOURCE
assert "uint8_t right_tile = (x+15u) >> 3;" in SOURCE
assert "uint8_t bottom_tile = (y+15u) >> 3;" in SOURCE


def advance(phase: int, terrain: int, escaping: bool = False) -> tuple[int, bool]:
    """Model UpdateGhostRematerialization(): return phase, still_ghost."""
    if escaping:
        return phase, True
    if terrain & DIRT:
        return IN_DIRT, True
    if phase == IN_DIRT and terrain == 0:
        return 0, False
    return phase, True


def footprint_terrain(tiles: list[list[int]], x: int, y: int) -> int:
    """Model the source's complete 16x16 footprint scan."""
    height = len(tiles)
    width = len(tiles[0])
    right = x + 15
    bottom = y + 15
    if right >= width * 8 or bottom >= height * 8:
        return BLOCKED
    result = 0
    for ty in range(y >> 3, (bottom >> 3) + 1):
        for tx in range(x >> 3, (right >> 3) + 1):
            cell = tiles[ty][tx]
            if cell == BLOCKED:
                result |= BLOCKED
            elif cell == DIRT:
                result |= DIRT
    return result


# A 16x16 object covers 2x2 cells when aligned and 3x3 when offset.
open_map = [[0] * 5 for _ in range(5)]
assert footprint_terrain(open_map, 8, 8) == 0
assert footprint_terrain(open_map, 9, 9) == 0
open_map[2][2] = DIRT
assert footprint_terrain(open_map, 9, 9) == DIRT
open_map[2][2] = BLOCKED
assert footprint_terrain(open_map, 9, 9) == BLOCKED
assert footprint_terrain(open_map, 32, 8) == BLOCKED


# A ghost may not instantly reappear in the open tunnel where it started.
phase, ghost = advance(ENTERING, 0)
assert (phase, ghost) == (ENTERING, True)

# Any overlap with intact dirt arms rematerialization, including mixed edge cells.
phase, ghost = advance(phase, DIRT)
assert (phase, ghost) == (IN_DIRT, True)
phase, ghost = advance(phase, DIRT | BLOCKED)
assert (phase, ghost) == (IN_DIRT, True)

# Rock/edge occupancy cannot rematerialize the monster.
phase, ghost = advance(phase, BLOCKED)
assert (phase, ghost) == (IN_DIRT, True)

# The complete footprint must finally be open.
phase, ghost = advance(phase, 0)
assert (phase, ghost) == (0, False)

# The final escaping enemy remains ghosted through its off-screen route.
phase, ghost = advance(IN_DIRT, 0, escaping=True)
assert (phase, ghost) == (IN_DIRT, True)

print("Ghost rematerialization geometry/state contract: PASS")
print("  starting tunnel cannot immediately cancel ghost mode")
print("  intact-dirt overlap arms reappearance")
print("  rock/edge overlap blocks reappearance")
print("  full 16x16 open footprint rematerializes")
print("  escaping final enemy remains ghosted")
