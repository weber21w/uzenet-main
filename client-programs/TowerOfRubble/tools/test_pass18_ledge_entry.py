#!/usr/bin/env python3
"""Host-side regression checks for Pass 18 ledge entry rules."""

TILE = 8
SCREEN_W = 30
SCREEN_H = 24
STATE_RIGHT = 0x80
STATE_IDLE = 0
STATE_HANG = 4


def solid(grid: set[tuple[int, int]], x: int, y: int) -> bool:
    return 0 <= x < SCREEN_W and 0 <= y < SCREEN_H and (x, y) in grid


def can_grab(grid: set[tuple[int, int]], wall_x: int, wall_y: int, player_x: int) -> bool:
    if not (0 <= wall_x < SCREEN_W and 0 <= player_x < SCREEN_W):
        return False
    if not solid(grid, wall_x, wall_y):
        return False
    if wall_y and solid(grid, wall_x, wall_y - 1):
        return False
    if solid(grid, player_x, wall_y):
        return False
    return True


def enter_hang(grid: set[tuple[int, int]], wall_x: int, wall_y: int, right: bool):
    player_x = wall_x - 1 if right else wall_x + 1
    if not can_grab(grid, wall_x, wall_y, player_x):
        return None
    return player_x * TILE, wall_y * TILE, STATE_HANG | (STATE_RIGHT if right else 0)


def main() -> None:
    row = 10

    # Same exposed block is accepted by both directions and snaps exactly.
    grid = {(12, row)}
    assert enter_hang(grid, 12, row, True) == (11 * TILE, row * TILE, STATE_HANG | STATE_RIGHT)
    assert enter_hang(grid, 12, row, False) == (13 * TILE, row * TILE, STATE_HANG)

    # A block in the middle of a column is not a ledge.
    assert enter_hang({(12, row), (12, row - 1)}, 12, row, True) is None

    # A solid player cell cannot become an inside-block hang.
    assert enter_hang({(12, row), (11, row)}, 12, row, True) is None

    # Off-screen probes remain rejected.
    assert enter_hang({(0, row)}, 0, row, True) is None
    assert enter_hang({(SCREEN_W - 1, row)}, SCREEN_W - 1, row, False) is None

    # Falling to idle must preserve facing before the side-grab decision.
    falling_right = STATE_RIGHT | 8
    landed = (falling_right & STATE_RIGHT) | STATE_IDLE
    assert landed & STATE_RIGHT
    assert enter_hang({(12, row)}, 12, row, bool(landed & STATE_RIGHT))[2] & STATE_RIGHT

    print("PASS: Pass 18 ledge entry")


if __name__ == "__main__":
    main()
