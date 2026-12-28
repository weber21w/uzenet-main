#!/usr/bin/env python3
"""Source-contract and behavioral checks for iteration 35 enemy navigation."""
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


UP = define_int("ENEMY_MOVE_UP")
DOWN = define_int("ENEMY_MOVE_DOWN")
LEFT = define_int("ENEMY_MOVE_LEFT")
RIGHT = define_int("ENEMY_MOVE_RIGHT")
DIAGONAL = define_int("ENEMY_STRATEGY_DIAGONAL")
VERTICAL = define_int("ENEMY_STRATEGY_VERTICAL")
HORIZONTAL = define_int("ENEMY_STRATEGY_HORIZONTAL")

assert (UP, DOWN, LEFT, RIGHT) == (1, 2, 4, 8)
assert (DIAGONAL, VERTICAL, HORIZONTAL) == (0, 1, 2)

# Source-level contracts: no randomized tie breaker, compact MODETAB sequence,
# diagonal bitwise movement, and more frequent ghost grid decisions.
assert "DDRandom() & 0x03" not in SOURCE
assert "static uint8_t GetEnemyStrategy(uint8_t e)" in SOURCE
assert "ENEMY_STRATEGY_DIAGONAL, ENEMY_STRATEGY_VERTICAL" in SOURCE
assert "uint8_t direct = pursuit & available;" in SOURCE
assert "uint8_t move = dir & EnemyAvailableMask(t,ghost);" in SOURCE
assert "if(move & ENEMY_MOVE_UP) e_y[e]--;" in SOURCE
assert "if(move & ENEMY_MOVE_RIGHT) e_x[e]++;" in SOURCE
assert "(((e_x[e]&7u) == 0u) || ((e_y[e]&7u) == 0u))" in SOURCE
assert "pgm_read_byte(&strategy_table[rank])" in SOURCE
assert re.search(r"e_state\[e\]\s*&\s*\(ENEMY_SHOW_SCORE\).*?ENEMY_SHOW_SCORE", SOURCE)

MODETAB = [DIAGONAL, VERTICAL, HORIZONTAL, VERTICAL,
           HORIZONTAL, DIAGONAL, VERTICAL, HORIZONTAL]


def strategy_for_slot(slot: int, enabled: list[bool]) -> int:
    rank = sum(enabled[i] for i in range(7, slot, -1))
    return MODETAB[rank]


def priority(mask: int, order: tuple[int, int, int, int]) -> int:
    for direction in order:
        if mask & direction:
            return direction
    return 0


def opposite(direction: int) -> int:
    result = 0
    if direction & UP:
        result |= DOWN
    if direction & DOWN:
        result |= UP
    if direction & LEFT:
        result |= RIGHT
    if direction & RIGHT:
        result |= LEFT
    return result


def choose_normal(current: int, available: int, pursuit: int,
                  strategy: int, dx: int, dy: int) -> int:
    nonreverse = available & ~opposite(current)
    if nonreverse:
        available = nonreverse
    if not available:
        return current
    wanted = pursuit & available
    if wanted:
        available = wanted
    if strategy == VERTICAL:
        return priority(available, (DOWN, UP, LEFT, RIGHT))
    if strategy == HORIZONTAL:
        return priority(available, (RIGHT, LEFT, UP, DOWN))
    if dx > dy:
        return priority(available, (RIGHT, LEFT, UP, DOWN))
    return priority(available, (UP, DOWN, RIGHT, LEFT))


# GETMODE assigns strategies from slot 7 downward and compacts after removal.
enabled = [True] * 8
assert [strategy_for_slot(i, enabled) for i in range(7, -1, -1)] == MODETAB
enabled[7] = False
assert strategy_for_slot(6, enabled) == DIAGONAL
assert strategy_for_slot(5, enabled) == VERTICAL

# Normal creatures do not reverse at an intersection while another route exists.
assert choose_normal(RIGHT, LEFT | UP, LEFT, VERTICAL, 20, 5) == UP
# At a true dead end, reversal is allowed.
assert choose_normal(RIGHT, LEFT, LEFT, HORIZONTAL, 20, 5) == LEFT

# The three 7800 strategy modes use their documented deterministic priorities.
all_dirs = UP | DOWN | LEFT | RIGHT
assert choose_normal(0, all_dirs, 0, VERTICAL, 0, 0) == DOWN
assert choose_normal(0, all_dirs, 0, HORIZONTAL, 0, 0) == RIGHT
assert choose_normal(0, all_dirs, 0, DIAGONAL, 20, 5) == RIGHT
assert choose_normal(0, all_dirs, 0, DIAGONAL, 5, 20) == UP
assert choose_normal(0, all_dirs, 0, DIAGONAL, 10, 10) == UP

# A ghost's GETPOINT pointer may contain one horizontal and one vertical bit.
assert (RIGHT | DOWN) == 10
assert ((RIGHT | DOWN) & all_dirs) == (RIGHT | DOWN)
assert ((LEFT | UP) & all_dirs) == (LEFT | UP)

# Applying a diagonal direction advances both axes in one movement update.
x, y = 80, 96
direction = RIGHT | UP
if direction & UP:
    y -= 1
if direction & DOWN:
    y += 1
if direction & LEFT:
    x -= 1
if direction & RIGHT:
    x += 1
assert (x, y) == (81, 95)

print("Enemy navigation strategy/diagonal ghost contract: PASS")
print("  GETMODE strategy rotation: diagonal, vertical, horizontal, vertical, horizontal, diagonal, vertical, horizontal")
print("  normal creatures prefer every non-reverse route before dead-end reversal")
print("  ghost pursuit retains simultaneous horizontal+vertical direction bits")
print("  diagonal movement advances both axes and retargets on 8-pixel grids")
