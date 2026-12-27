#!/usr/bin/env python3
"""Source-contract and behavioral checks for optimized player movement."""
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


UP = define_int("PLAYER_UP")
DOWN = define_int("PLAYER_DOWN")
LEFT = define_int("PLAYER_LEFT")
RIGHT = define_int("PLAYER_RIGHT")
POINTS = define_int("ROCK_POINTS_FIRST_FRAME")
CRUMBLE_PASS = define_int("ROCK_CRUMBLE_PASS_FRAME")

assert (UP, DOWN, LEFT, RIGHT) == (1, 2, 4, 8)
assert (CRUMBLE_PASS, POINTS) == (7, 12)

# Source-level contracts for the table-driven 7800 FOO/BAR reduction.
assert "static const uint8_t player_direction_table[16] PROGMEM" in SOURCE
assert "0, PLAYER_UP, PLAYER_DOWN, 0" in SOURCE
assert "PLAYER_LEFT, PLAYER_UP, PLAYER_LEFT, 0" in SOURCE
assert "PLAYER_RIGHT, PLAYER_RIGHT, PLAYER_DOWN, 0" in SOURCE
assert "(pad & DIRECTIONAL_BTN) >> 4" in SOURCE
assert "uint8_t requested_dir = GetPreferredPlayerDirection(padState);" in SOURCE
assert "MovePlayer(requested_dir);" in SOURCE

# Source-level contracts for prospective movement and live-rock collision.
assert "static bool PlayerMoveBlockedByRock(uint8_t direction)" in SOURCE
assert "int16_t nx" not in SOURCE
assert "uint8_t far_x = nx+15" in SOURCE
assert "uint8_t far_y = ny+15" in SOURCE
assert "GetTile(tx,ny>>3)" in SOURCE
assert "GetTile(tx,far_y>>3)" in SOURCE
assert "GetTile(nx>>3,ty)" in SOURCE
assert "GetTile(far_x>>3,ty)" in SOURCE
assert "for(uint8_t i=0;i<MAX_ACTIVE_ROCKS;i++)" in SOURCE
assert "rframe >= ROCK_POINTS_FIRST_FRAME" in SOURCE
assert "direction == PLAYER_DOWN && rframe >= ROCK_CRUMBLE_PASS_FRAME" in SOURCE
assert "far_x >= rock_x && nx <= rock_x+15" in SOURCE
assert "far_y >= r_y[i] && ny <= r_y[i]+15" in SOURCE
assert "while(steps--){\n\t\tif(PlayerMoveBlockedByRock(direction))" in SOURCE

# Uzebox input is active high. This models the 7800 FOO/BAR selection after
# converting the active-low SWCHA nibble: illegal opposite pairs cancel, while
# the four legal diagonals use a cyclic priority.
def choose_direction(dirs: int) -> int:
    if (dirs & (LEFT | RIGHT)) == (LEFT | RIGHT):
        return 0
    if (dirs & (UP | DOWN)) == (UP | DOWN):
        return 0
    if (dirs & (RIGHT | UP)) == (RIGHT | UP):
        return RIGHT
    if dirs & UP:
        return UP
    if dirs & LEFT:
        return LEFT
    if dirs & DOWN:
        return DOWN
    if dirs & RIGHT:
        return RIGHT
    return 0


assert choose_direction(0) == 0
assert choose_direction(UP) == UP
assert choose_direction(DOWN) == DOWN
assert choose_direction(LEFT) == LEFT
assert choose_direction(RIGHT) == RIGHT
assert choose_direction(UP | RIGHT) == RIGHT   # east over north
assert choose_direction(UP | LEFT) == UP       # north over west
assert choose_direction(DOWN | LEFT) == LEFT   # west over south
assert choose_direction(DOWN | RIGHT) == DOWN  # south over east
assert choose_direction(LEFT | RIGHT) == 0
assert choose_direction(UP | DOWN) == 0
assert choose_direction(UP | DOWN | LEFT) == 0
assert choose_direction(LEFT | RIGHT | UP) == 0
assert choose_direction(UP | DOWN | LEFT | RIGHT) == 0


def overlaps_after_step(px: int, py: int, direction: int,
                        rx: int, ry: int, rock_frame: int) -> bool:
    nx, ny = px, py
    if direction == LEFT:
        nx -= 1
    elif direction == RIGHT:
        nx += 1
    elif direction == UP:
        ny -= 1
    elif direction == DOWN:
        ny += 1
    else:
        return True

    if rock_frame >= POINTS:
        return False
    if direction == DOWN and rock_frame >= CRUMBLE_PASS:
        return False
    return nx + 15 >= rx and nx <= rx + 15 and ny + 15 >= ry and ny <= ry + 15


# A player exactly beside a rock is clear until the next pixel would overlap it.
assert overlaps_after_step(16, 32, RIGHT, 32, 32, 1)
assert not overlaps_after_step(16, 32, LEFT, 32, 32, 1)
assert not overlaps_after_step(16, 32, RIGHT, 32, 64, 1)
# Score objects are visual only.
assert not overlaps_after_step(16, 32, RIGHT, 32, 32, POINTS)
# TUMBLE 7+ permits the original south-through-crumble exception only.
assert not overlaps_after_step(32, 16, DOWN, 32, 32, CRUMBLE_PASS)
assert overlaps_after_step(16, 32, RIGHT, 32, 32, CRUMBLE_PASS)

# Full leading-edge sampling catches a rock under either half of the player.
def leading_tiles(px: int, py: int, direction: int) -> tuple[tuple[int, int], tuple[int, int]]:
    nx, ny = px, py
    if direction == LEFT:
        nx -= 1
        tx = nx // 8
        return (tx, ny // 8), (tx, (ny + 15) // 8)
    if direction == RIGHT:
        nx += 1
        tx = (nx + 15) // 8
        return (tx, ny // 8), (tx, (ny + 15) // 8)
    if direction == UP:
        ny -= 1
        ty = ny // 8
        return (nx // 8, ty), ((nx + 15) // 8, ty)
    ny += 1
    ty = (ny + 15) // 8
    return (nx // 8, ty), ((nx + 15) // 8, ty)


assert leading_tiles(16, 17, RIGHT) == ((4, 2), (4, 4))
assert leading_tiles(17, 16, DOWN) == ((2, 4), (4, 4))

print("Player input arbitration/live-rock collision contract: PASS")
print("  legal diagonals use east>north>west>south cyclic priority")
print("  opposite direction pairs cancel instead of taking source branch order")
print("  both halves of the prospective leading edge are checked for map rocks")
print("  active rocks block overlap until score display, with south-through-crumble parity")
