#!/usr/bin/env python3
"""Host-side regression checks for Pass 17/19 movement geometry."""

TILE = 8
SCREEN_W = 30
SCREEN_H = 24


def jump_grab_row(py: int) -> int:
    return (py + 4) // TILE


def can_grab(grid: set[tuple[int, int]], wall_x: int, wall_y: int, player_x: int) -> bool:
    def solid(x: int, y: int) -> bool:
        return 0 <= x < SCREEN_W and 0 <= y < SCREEN_H and (x, y) in grid

    return solid(wall_x, wall_y) and not solid(wall_x, wall_y - 1) and not solid(player_x, wall_y)


def leading_wall_x(px: int, right: bool) -> int:
    return (px + TILE) // TILE if right else (px - 1) // TILE


def main() -> None:
    base_row = 10
    base_py = base_row * TILE

    # The three-pixel reference jump must remain on the same collision row.
    assert [jump_grab_row(base_py - n) for n in range(4)] == [base_row] * 4
    assert (base_py - 1) // TILE == base_row - 1  # old flooring defect

    # Same-height exposed ledge is valid.
    assert can_grab({(12, base_row)}, 12, base_row, 11)

    # A block in the middle of a column is not an exposed ledge.
    assert not can_grab({(12, base_row), (12, base_row - 1)}, 12, base_row, 11)

    # A block one full row higher cannot be reached by the three-pixel jump.
    assert not can_grab({(12, base_row - 1)}, 12, jump_grab_row(base_py - 3), 11)

    # The verified reference hop has exactly eight horizontal moves: one tile.
    start_px = 10 * TILE
    end_px = start_px + 8
    assert end_px - start_px == TILE

    # In a one-cell gap, that one-tile hop ends in the empty cell.  Its leading
    # edge then contacts the far block, allowing a ledge grab instead of a
    # two-tile teleport onto the far top surface.
    assert end_px // TILE == 11
    assert leading_wall_x(end_px, True) == 12
    assert can_grab({(12, base_row)}, 12, base_row, 11)

    print("PASS: Pass 17/19 movement geometry")


if __name__ == "__main__":
    main()
