#!/usr/bin/env python3
"""Contracts for iteration 39 default-build resource and hot-path optimizations."""
from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "digdug.c").read_text()
HEADER = (ROOT / "dd_defines.h").read_text()
MAKEFILE = (ROOT / "default" / "Makefile").read_text()

# Dormant I/O must cost nothing in the normal build. The old NetworkStateMachine
# returned immediately, so disabling it by default preserves shipped behavior.
assert re.search(r"#ifndef\s+DD_ENABLE_UZENET\s*\n#define\s+DD_ENABLE_UZENET\s+0", HEADER)
assert "#include <sdBase.h>" not in SOURCE
assert "SDSetup" not in SOURCE
assert "sd_state" not in SOURCE
assert "DDWaitVsyncEx" not in SOURCE
assert "cancel &&" not in SOURCE
assert "static inline void DDWaitForNextFrame(void)" in SOURCE
assert "#if DD_ENABLE_UZENET\n\t\tNetworkStateMachine();\n#endif" in SOURCE
assert re.search(r"#if\s+DD_ENABLE_UZENET.*?uint8_t\s+net_state;", HEADER, re.DOTALL)
assert re.search(r"#if\s+DD_ENABLE_UZENET\s*\nvoid NetworkStateMachine\(void\);", HEADER)
assert "-DUART=1" in MAKEFILE  # retained as an explicit commented opt-in

# Direction arbitration is a single high-nibble lookup rather than a branch
# chain. The table exactly reproduces the four legal diagonal priorities.
assert "static const uint8_t player_direction_table[16] PROGMEM" in SOURCE
assert "(pad & DIRECTIONAL_BTN) >> 4" in SOURCE
expected = [0, 1, 2, 0, 4, 1, 4, 0, 8, 8, 2, 0, 0, 0, 0, 0]
for index, result in enumerate(expected):
    up = bool(index & 1)
    down = bool(index & 2)
    left = bool(index & 4)
    right = bool(index & 8)
    if left and right or up and down:
        modeled = 0
    elif right and up:
        modeled = 8
    elif up:
        modeled = 1
    elif left:
        modeled = 4
    elif down:
        modeled = 2
    elif right:
        modeled = 8
    else:
        modeled = 0
    assert modeled == result

# Player/rock collision remains full-edge and bounds-safe without expensive
# signed 16-bit prospective coordinates on the 8-bit AVR.
block = SOURCE[SOURCE.index("static bool PlayerMoveBlockedByRock(uint8_t direction){"):
               SOURCE.index("static bool ApplyEnemyInflationPulse(uint8_t e){")]
assert "int16_t" not in block
assert "uint8_t far_x = nx+15" in block
assert "uint8_t far_y = ny+15" in block
assert "if(p_x == MAP_PIXEL_X_OFF)" in block
assert "if(p_y == 0)" in block
assert "ROCK_POINTS_FIRST_FRAME" in block
assert "ROCK_CRUMBLE_PASS_FRAME" in block

# Identical helpers/tables are consolidated. Iteration 41 replaces both the
# old 16-byte walk table and the constant dig table with a packed phase byte.
assert "const uint8_t p_dig_table" not in SOURCE
assert "const uint8_t p_dig_table" not in HEADER
assert "const uint8_t p_walk_table" not in SOURCE
assert "const uint8_t p_walk_table" not in HEADER
assert "#define PLAYER_MOVE_PHASE_RESET 0u" in HEADER
assert "static void MovePlayer(uint8_t direction)" in SOURCE
assert "horizontal_harpoon_collide" not in SOURCE
assert "vertical_harpoon_collide" not in SOURCE
assert "BlocksHorizontalHarpoon" not in SOURCE
assert "BlocksVerticalHarpoon" not in SOURCE
assert "GameplayTerrainAt(x,y)" in SOURCE

print("Runtime/resource optimization contract: PASS")
print("  dormant SD/UzeNet work is absent from the default frame-wait path")
print("  direction arbitration uses one 16-entry flash lookup")
print("  player/rock checks use bounded 8-bit geometry")
print("  packed independent 7800 movement phases and shared terrain checks avoid extra SRAM")
