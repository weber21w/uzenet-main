#!/usr/bin/env python3
"""Source-contract and timing checks for iteration 33's Fygar flame driver."""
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


step = define_int("FYGAR_FLAME_CADENCE_STEP")
warning = define_int("FYGAR_WARNING_FRAMES")
grow = define_int("FYGAR_FLAME_GROW_FRAMES")
hold = define_int("FYGAR_FLAME_HOLD_FRAMES")
total = warning + grow + hold

assert step == 16, "7800 FLAMTIME should advance by the effective +16 step"
assert (warning, grow, hold, total) == (24, 3, 7, 34)

cadence = 0
overflows: list[int] = []
for opportunity in range(1, 49):
    old = cadence
    cadence = (cadence + step) & 0xFF
    if cadence < old:
        overflows.append(opportunity)
assert overflows == [16, 32, 48], overflows

lengths: list[int] = []
for atime in range(total):
    if atime < warning:
        lengths.append(0)
    else:
        lengths.append(min((atime - warning) + 1, 3))
assert lengths[:warning] == [0] * warning
assert lengths[warning:warning + grow] == [1, 2, 3]
assert lengths[warning + grow:] == [3] * hold

assert "TryStartFygarAttack(e);" in SOURCE
assert "if(can_advance){" in SOURCE
assert "bool can_advance = !draw_only && EnemyCanAdvance(e);" in SOURCE
assert "facing_player" not in SOURCE
assert "SET_FLAME_OWNER(e);" in SOURCE
assert "if(FLAME_OWNER() != FLAME_OWNER_NONE)" in SOURCE
assert "uint8_t flame_owner;" not in HEADER

print("Fygar flame cadence/state contract: PASS")
print(f"  attack opportunity every {256 // step} eligible grid decisions")
print(f"  warning: {warning} frames")
print(f"  flame growth: {grow} frames")
print(f"  maximum flame hold: {hold} frames")
print(f"  total attack state: {total} timer frames")
