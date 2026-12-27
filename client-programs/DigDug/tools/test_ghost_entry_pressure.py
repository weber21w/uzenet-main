#!/usr/bin/env python3
"""Source-contract and behavioral checks for iteration 36 ghost entry pressure."""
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
BASE = define_int("GHOST_BASE_PRESSURE")
FLEE = define_int("GHOST_FLEE_PRESSURE")
IDLE_SHIFT = define_int("GHOST_IDLE_SHIFT")
COOLDOWN = define_int("GHOST_FORCE_COOLDOWN")

assert (UP, DOWN, LEFT, RIGHT) == (1, 2, 4, 8)
assert (BASE, FLEE, IDLE_SHIFT, COOLDOWN) == (10, 32, 5, 240)

# Source contracts: deterministic GHOSTER-style accumulator, no random ghost
# fallback, route-gated GOGHOST behavior, and complete reset coverage.
assert "static bool EnemyGhostWindowReady(uint8_t e)" in SOURCE
assert "pressure += GHOST_BASE_PRESSURE + ((uint16_t)p_round << 1);" in SOURCE
assert "pressure += GHOST_FLEE_PRESSURE;" in SOURCE
assert "pressure += p_idle >> GHOST_IDLE_SHIFT;" in SOURCE
assert "if(pressure > 0xffu)" in SOURCE
assert "p_idle = 0;" in SOURCE
assert "return p_ghostout == 0;" in SOURCE
assert "((DDRandom() + e + p_round) & 0x1F)" not in SOURCE
assert "if(available && !(available & (uint8_t)~reverse))" in SOURCE
assert "return wanted && !(wanted & available);" in SOURCE
assert "p_ghostout = GHOST_FORCE_COOLDOWN;" in SOURCE
assert SOURCE.count("p_ghosttime = 0;") >= 3


def pressure_step(ghosttime: int, round_index: int, idle: int,
                  fleeing: bool, ghostout: int) -> tuple[int, bool, int]:
    pressure = ghosttime + BASE + round_index * 2
    if fleeing:
        pressure += FLEE
    pressure += idle >> IDLE_SHIFT
    carried = pressure > 0xFF
    return pressure & 0xFF, carried or ghostout == 0, 0 if carried else idle


def should_ghost(current: int, available: int, wanted: int, ready: bool) -> bool:
    if not current or not ready:
        return False
    reverse = 0
    if current & UP:
        reverse |= DOWN
    if current & DOWN:
        reverse |= UP
    if current & LEFT:
        reverse |= RIGHT
    if current & RIGHT:
        reverse |= LEFT
    if available and not (available & ~reverse):
        return True
    return bool(wanted and not (wanted & available))


# Before GHOSTOUT expires, ordinary low-pressure decisions remain in tunnels.
ghosttime, ready, idle = pressure_step(0, 0, 0, False, 200)
assert (ghosttime, ready, idle) == (10, False, 0)

# Expired GHOSTOUT opens a deterministic opportunity, but an usable desired
# path still prevents ghosting.
ghosttime, ready, _ = pressure_step(10, 0, 0, False, 0)
assert ready
assert not should_ghost(RIGHT, RIGHT | UP, RIGHT, ready)

# A sole reverse route selects GOGHOST.
assert should_ghost(RIGHT, LEFT, LEFT, True)
# A non-reverse route exists, but none matches GETPOINT's desired direction.
assert should_ghost(RIGHT, UP | DOWN, LEFT, True)
# An alternate route matching pursuit avoids ghost mode.
assert not should_ghost(RIGHT, UP | DOWN, UP, True)

# Higher racks, idle Dig Dug, and FLEE can overflow GHOSTIME before the four-
# second window expires; overflow clears the idle accumulator as in GHOSTER.
ghosttime, ready, idle = pressure_step(220, 12, 224, True, 180)
assert ready
assert ghosttime == ((220 + 10 + 24 + 32 + 7) & 0xFF)
assert idle == 0

print("Ghost entry pressure/route contract: PASS")
print("  GHOSTIME pressure is deterministic and rack/idle/FLEE weighted")
print("  GHOSTOUT expiry permits, but does not force, a ghost transition")
print("  GOGHOST requires a sole reverse route or unavailable pursuit route")
print("  random 1-in-32 ghost entry fallback is absent")
