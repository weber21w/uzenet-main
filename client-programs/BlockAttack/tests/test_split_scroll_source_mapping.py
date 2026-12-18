#!/usr/bin/env python3
"""Exhaustive model of the assembly field-row/fine-Y advance contract."""

VISIBLE_TILE_ROWS = 24
GUARD_TILE_ROWS = 2
SCANLINES = 192


def asm_sequence(scroll: int):
    row = scroll >> 3
    fine = scroll & 7
    visible_left = VISIBLE_TILE_ROWS - row
    source_row = row
    in_guard = False
    guard_row = 0
    out = []

    for line in range(SCANLINES):
        logical_source = VISIBLE_TILE_ROWS + guard_row if in_guard else source_row
        out.append((logical_source, fine))
        if line == SCANLINES - 1:
            break
        fine += 1
        if fine == 8:
            fine = 0
            if visible_left:
                visible_left -= 1
                if visible_left == 0:
                    in_guard = True
                    guard_row = 0
                else:
                    source_row += 1
            else:
                guard_row += 1
    return out


for scroll in range(16):
    seq = asm_sequence(scroll)
    assert len(seq) == SCANLINES
    for line, got in enumerate(seq):
        absolute = scroll + line
        expected = (absolute >> 3, absolute & 7)
        assert got == expected, (scroll, line, got, expected)
        assert got[0] < VISIBLE_TILE_ROWS + GUARD_TILE_ROWS

# P1/P2 state is completely independent: every pair of phases must map to its
# own expected sequence while the center remains unscrolled.
for p1 in range(16):
    a = asm_sequence(p1)
    for p2 in range(16):
        b = asm_sequence(p2)
        assert a[0] == (p1 >> 3, p1 & 7)
        assert b[0] == (p2 >> 3, p2 & 7)
        assert a[-1] == ((p1 + 191) >> 3, (p1 + 191) & 7)
        assert b[-1] == ((p2 + 191) >> 3, (p2 + 191) & 7)

print('split-scroll source mapping: all 16x16 independent phases and guard transitions verified')
