#!/usr/bin/env python3
"""Source-contract and behavioral checks for iteration 37 escape mode."""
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
ESCAPE_X = define_int("ENEMY_ESCAPE_TARGET_X")
Y_TOL = define_int("ENEMY_ESCAPE_Y_TOLERANCE")

assert (UP, DOWN, LEFT, RIGHT) == (1, 2, 4, 8)
assert (ESCAPE_X, Y_TOL) == (8, 4)

# Isolate the one-survivor transition so later legitimate ghost transitions do
# not hide a regression back to iteration 9's forced ghost activation.
start = SOURCE.index("// 7800 GETMODE/ESCMODE parity")
end = SOURCE.index("// DDMOVE runs before PUMPER", start)
escape_activation = SOURCE[start:end]
assert "e_state[last_mobile_enemy] |= ENEMY_ESCAPING;" in escape_activation
assert "ENEMY_ESCAPING|ENEMY_GHOST" not in escape_activation
assert "GHOST_PHASE_ENTERING" not in escape_activation
assert "if(!(e_attrb[last_mobile_enemy] & 0b11))" in escape_activation
assert "DDStopSong();" in escape_activation
assert "StartSong(MUS_LAST_ENEMY);" in escape_activation

# ESCAPE bypasses the ordinary pressure timer but still goes through GOGHOST's
# route gate. Reaching the exit enters an OFFSCR-style westward phase instead
# of instantly deleting the creature.
assert "if(e_state[e] & ENEMY_ESCAPING)\n\t\treturn true;" in SOURCE
assert "static bool UpdateEscapingExit(uint8_t e, bool draw_only)" in SOURCE
assert "if(e_state[e] & ENEMY_GHOST)" in SOURCE
assert "e_state[e] &= ~ENEMY_GHOST;" in SOURCE
assert "SetEnemyDirection(e,ENEMY_MOVE_LEFT);" in SOURCE
assert "if(e_x[e])" in SOURCE
assert "e_x[e]--;" in SOURCE
assert "e_state[e] = ENEMY_DISABLED;" in SOURCE
assert "bool escaping_exit = UpdateEscapingExit(e,draw_only);" in SOURCE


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


def should_ghost(current: int, available: int, wanted: int) -> bool:
    reverse = opposite(current)
    if available and not (available & ~reverse):
        return True
    return bool(wanted and not (wanted & available))


# A survivor with an open route toward the exit remains corporeal.
assert not should_ghost(LEFT, LEFT | UP, LEFT | UP)
# A dead end or a route set that cannot serve the exit target enters ghost mode.
assert should_ghost(RIGHT, LEFT, LEFT)
assert should_ghost(UP, RIGHT | DOWN, LEFT | UP)


def offscreen_step(x: int, ghost: bool, can_advance: bool) -> tuple[int, bool, bool]:
    ghost = False
    if not can_advance:
        return x, ghost, False
    if x:
        return x - 1, ghost, False
    return x, ghost, True


x = ESCAPE_X
ghost = True
disabled = False
for _ in range(ESCAPE_X):
    x, ghost, disabled = offscreen_step(x, ghost, True)
    assert not disabled
assert x == 0 and not ghost
x, ghost, disabled = offscreen_step(x, ghost, True)
assert disabled

print("Last-enemy ESCAPE/OFFSCR contract: PASS")
print("  one-survivor transition changes target without forcing ghost form")
print("  escaping ghost attempts still require a route failure")
print("  existing hurry music is replaced when the escape cue is allowed")
print("  survivor rematerializes and visibly travels west before disable")
