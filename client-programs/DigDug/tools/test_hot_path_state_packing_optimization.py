#!/usr/bin/env python3
"""Contracts and exhaustive small models for iteration 40 optimizations."""
from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "digdug.c").read_text()
HEADER = (ROOT / "dd_defines.h").read_text()

# Draw-only player calls no longer carry a runtime flag through the large player
# update function. Round intro and pause paths use the static draw helper;
# the logo sequence now animates its own walk/attack/pump poses.
assert "uint8_t UpdatePlayer(void);" in HEADER
assert "uint8_t UpdatePlayer(void){" in SOURCE
assert "UpdatePlayer(bool draw_only)" not in SOURCE
assert "static void DrawStaticPlayer(void)" in SOURCE
assert SOURCE.count("DrawStaticPlayer();") >= 3
assert "if(draw_only)" not in SOURCE[SOURCE.index("uint8_t UpdatePlayer(void){"):SOURCE.index("static uint8_t AbsDiffU8")]

# Previously separate one-byte flags remain packed into state bytes. Iteration
# 41 further folds bonus state/timer and the reload snapshot into 16-bit words.
for removed in (
    "p_rock_death_pending", "bonus_bg_valid", "level_snapshot_valid",
    "r_fell_snapshot", "bonus_type_snapshot", "dd_gameplay_font_active",
    "bonus_state_snapshot", "bonus_rock_snapshot", "bonus_score_snapshot",
):
    assert removed not in SOURCE
    assert removed not in HEADER
assert "#define PLAYER_ROCK_DEATH_PENDING\t16" in HEADER
assert "#define GAME_GAMEPLAY_FONT_ACTIVE\t4" in HEADER
assert "#define BONUS_PACKED_BG_VALID\t0x8000u" in HEADER
assert "uint16_t bonus_snapshot = (p_bonus_timer & 0x0fffu) |" in SOURCE
assert "((uint16_t)ROCKS_FELL() << 12)" in SOURCE
assert "if(bonus_snapshot == 0xffffu)" in SOURCE
assert "r_fell = (uint8_t)(bonus_snapshot >> 12) | (type << 4);" in SOURCE
assert "p_bonus_timer = bonus_snapshot & 0x0fffu;" in SOURCE
assert "uint16_t bonus_timer_snapshot;" not in HEADER

# Rock/dirt palette variants normalize to the original exact ID sets.
def old_rock(tile: int) -> bool:
    return any(base <= tile <= base + 3 for base in (1, 18, 35, 52))


def old_dirt(tile: int) -> bool:
    return tile in (5, 22, 39, 56)


def normalize(tile: int) -> int:
    if tile >= 34:
        tile -= 34
    if tile >= 17:
        tile -= 17
    return tile


for tile in range(256):
    new_rock = ((normalize(tile) - 1) & 0xFF) < 4
    new_dirt = normalize(tile) == 5
    assert new_rock == old_rock(tile), tile
    assert new_dirt == old_dirt(tile), tile

# The packed solidity mask must exactly reproduce the old per-direction test
# for all byte encodings. Ghosts may cross dirt (1/3) but not blocker value 2.
UP, DOWN, LEFT, RIGHT = 1, 2, 4, 8
DIRECTIONS = (UP, DOWN, LEFT, RIGHT)


def old_blocked(solidity: int, direction: int, ghost: bool) -> bool:
    shifts = ((UP, 6), (DOWN, 4), (LEFT, 2), (RIGHT, 0))
    for bit, shift in shifts:
        if direction & bit:
            value = (solidity >> shift) & 3
            if (value == 2) if ghost else (value != 0):
                return True
    return direction == 0


def available_mask(solidity: int, ghost: bool) -> int:
    available = 0
    direction = RIGHT
    while direction:
        value = solidity & 3
        if (value != 2) if ghost else (value == 0):
            available |= direction
        solidity >>= 2
        direction >>= 1
    return available


for solidity in range(256):
    for ghost in (False, True):
        available = available_mask(solidity, ghost)
        for direction in DIRECTIONS:
            assert bool(available & direction) == (not old_blocked(solidity, direction, ghost))
        # A corporeal multi-axis direction remains all-or-nothing; a ghost may
        # continue on whichever diagonal component remains open.
        if not ghost:
            for direction in range(1, 16):
                corporeal_move = direction if (available & direction) == direction else 0
                assert bool(corporeal_move) == (not old_blocked(solidity, direction, False))

assert "static uint8_t EnemyAvailableMask(uint8_t solidity, bool ghost)" in SOURCE
assert "EnemyDirBlocked" not in SOURCE
assert "uint8_t move = dir & EnemyAvailableMask(t,ghost);" in SOURCE
assert "if(!ghost && move != dir)" in SOURCE

# Direction reversal uses adjacent-bit swaps: U<->D and L<->R. Exhaust every
# possible low-nibble direction combination.
def old_opposite(direction: int) -> int:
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


for direction in range(16):
    swapped = ((direction & 0x05) << 1) | ((direction & 0x0A) >> 1)
    assert swapped == old_opposite(direction)

# Pop score table {2,3,4,5} is exactly layer+2 and no longer occupies flash.
assert "score_per_enemy" not in SOURCE
assert "score_per_enemy" not in HEADER
assert "(uint16_t)(layer + 2u) * 10u" in SOURCE
for layer in range(4):
    assert (layer + 2) * 10 == (2, 3, 4, 5)[layer] * 10

# Visible flower output is equivalent for every 8-bit round number despite
# replacing 16-bit division/modulo with bounded subtraction.
def old_flowers(round_index: int) -> tuple[int, int]:
    rack = round_index + 1
    big, small = divmod(rack, 10)
    drawn_big = min(big, 12)
    drawn_small = min(small, 12 - drawn_big)
    return drawn_big, drawn_small


def new_flowers(round_index: int) -> tuple[int, int]:
    remainder = round_index
    big = 0
    while remainder >= 10 and big < 12:
        remainder -= 10
        big += 1
    small = 0
    if big < 12:
        small = remainder + 1
        if small == 10:
            big += 1
            small = 0
    return min(big, 12), min(small, 12 - min(big, 12))


for round_index in range(256):
    assert new_flowers(round_index) == old_flowers(round_index), round_index

print("Iteration 40 hot-path/state-packing contract: PASS")
print("  standalone flags and reload state remain packed into existing storage")
print("  tile predicates and enemy availability are exhaustively equivalent")
print("  normal movement remains all-or-nothing; ghosts retain partial-axis travel")
print("  score and flower arithmetic preserve all modeled outputs")
