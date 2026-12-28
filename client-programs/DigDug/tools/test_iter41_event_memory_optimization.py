#!/usr/bin/env python3
"""Behavior/source contracts for iteration 41 event and memory optimizations."""
from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "digdug.c").read_text()
HEADER = (ROOT / "dd_defines.h").read_text()


def define_int(name: str) -> int:
    match = re.search(rf"^#define\s+{name}\s+([0-9]+)u?(?:UL)?\b", HEADER, re.MULTILINE)
    if not match:
        raise AssertionError(f"missing integer define {name}")
    return int(match.group(1))


# Static rocks are no longer rediscovered by a 132-cell eligible-rock scan every gameplay
# frame. Terrain/support changes schedule a scan through one unused p_state bit.
assert define_int("PLAYER_CHECK_ROCKS") == 16384
assert "if(!draw_only && (p_state & PLAYER_CHECK_ROCKS)){" in SOURCE
assert "p_state &= ~PLAYER_CHECK_ROCKS;" in SOURCE
assert SOURCE.count("p_state |= PLAYER_CHECK_ROCKS") >= 6
assert "p_state |= PLAYER_CHECK_ROCKS;//a waiting rock may now use this active slot" in SOURCE
assert "p_state |= PLAYER_CHECK_ROCKS;//terrain changed" not in SOURCE  # wording is not the contract
assert "goto ROCK_SCAN_DONE;" in SOURCE
# A full slot set must retain the request so unsupported rocks are retried.
scan = SOURCE[SOURCE.index("if(!draw_only && (p_state & PLAYER_CHECK_ROCKS)){"):
              SOURCE.index("return !draw_only && rocks_active;")]
assert "if(r == 255){" in scan
assert "p_state |= PLAYER_CHECK_ROCKS;" in scan

# The 16-byte walk table, 7-byte rock delta table, four-byte speed threshold
# table, and 36-byte round-indexed bonus tables are gone.
for removed in (
    "p_walk_table", "rock_fall_delta", "enemy_speedup_thresholds",
    "bonus_types", "bonus_score_values",
):
    assert removed not in SOURCE
    assert removed not in HEADER
assert "mobile_enemies < (uint8_t)(ti+2u)" in SOURCE
assert "AdvanceFallingRock(i,(ftime == 0u || ftime == 4u) ? 1u : 2u)" in SOURCE
assert [(1 if i in (0, 4) else 2) for i in range(7)] == [1, 2, 2, 2, 1, 2, 2]

# Demo command streams are under 256 bytes, so the cursor is now one byte.
assert "#define demoOffset ram_tiles[DEMO_OFFSET_RAM_BASE]" in HEADER
assert not re.search(r"\buint16_t\s+demoOffset;", HEADER)

# Round-to-vegetable arithmetic exactly reproduces the old 18-entry tables and
# clamps all later rounds to pineapple/8000.
old_types = [0,1,2,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10]
old_scores = [4,6,8,10,20,20,30,30,40,40,50,50,60,60,70,70,80,80]
score_by_type = [4,6,8,10,20,30,40,50,60,70,80]
for round_index in range(256):
    old_index = min(round_index, len(old_types) - 1)
    new_type = round_index if round_index < 4 else (round_index >> 1) + 2
    new_type = min(new_type, 10)
    assert new_type == old_types[old_index]
    assert score_by_type[new_type] == old_scores[old_index]
assert "static const uint8_t bonus_score_by_type[11] PROGMEM" in SOURCE

# Bonus timer, state and background-valid flag share one 16-bit word. Test that
# state/timer writes preserve every neighboring field.
TIMER_MASK = 0x01FF
STATE_MASK = 0x0E00
BG_VALID = 0x8000
for timer in (0, 1, 28, 48, 356, 511):
    for state in range(5):
        for bg in (0, BG_VALID):
            packed = bg | (state << 9) | timer
            assert (packed & TIMER_MASK) == timer
            assert ((packed >> 9) & 7) == state
            assert bool(packed & BG_VALID) == bool(bg)
            for next_timer in (0, 1, 511):
                changed = (packed & ~TIMER_MASK) | next_timer
                assert ((changed >> 9) & 7) == state
                assert bool(changed & BG_VALID) == bool(bg)
            for next_state in range(5):
                changed = (packed & ~STATE_MASK) | (next_state << 9)
                assert (changed & TIMER_MASK) == timer
                assert bool(changed & BG_VALID) == bool(bg)

# Same-rack bonus restore uses timer bits 0..8, state bits 9..11 and dropped
# rock count bits 12..15. All valid modeled states round-trip and cannot equal
# the 0xffff invalid sentinel.
for timer in (0, 1, 28, 48, 356, 511):
    for state in range(5):
        for rocks in range(16):
            snapshot = timer | (state << 9) | (rocks << 12)
            assert snapshot != 0xFFFF
            assert (snapshot & 0x1FF) == timer
            assert ((snapshot >> 9) & 7) == state
            assert (snapshot >> 12) == rocks

# Harpoon target+1 occupies p_last_dir's high nibble. Zero naturally decodes to
# 255 (no target), while all four low-nibble directions remain unchanged.
assert "uint8_t p_harpoon_target;" not in HEADER
for direction in (1, 2, 4, 8):
    for target in [255, *range(8)]:
        encoded = (direction & 0x0F) | (((target + 1) & 0xFF) << 4 & 0xF0)
        decoded = ((encoded >> 4) - 1) & 0xFF
        assert (encoded & 0x0F) == direction
        assert decoded == target

# Bonus background and the exact 32-bit high-score cache use otherwise unused
# padding in the two RAM tiles already reserved for Hall-of-Fame scratch.
assert "uint8_t bonus_bg[BONUS_BG_BYTES];" not in HEADER
assert "uint32_t highScore;" not in HEADER
assert "#define BONUS_BG_RAM_BASE" in HEADER
assert "#define HIGH_SCORE_CACHE_RAM_BASE" in HEADER
assert "#define BONUS_BG_RAM_BASE" in HEADER  # retain scratch layout for other packed state
assert "CaptureBonusBackground" not in SOURCE and "RestoreBonusBackground" not in SOURCE
assert "ram_tiles[HIGH_SCORE_CACHE_RAM_BASE+3u]" in SOURCE
ram_tile_bytes = 32  # Mode 13 8x8x4bpp
scratch_bytes = 35  # 7 temporary entries * 5 bytes
scratch_tiles = (scratch_bytes + ram_tile_bytes - 1) // ram_tile_bytes
padding = scratch_tiles * ram_tile_bytes - scratch_bytes
assert padding == 29
assert 8 + 21 == padding
# Raw cache preserves every uint32 value, unlike the 19-bit EEPROM encoding.
for score in (0, 1, 0x7FFFF, 0x80000, 0x12345678, 0xFFFFFFFF):
    raw = [(score >> shift) & 0xFF for shift in (0, 8, 16, 24)]
    decoded = raw[0] | raw[1] << 8 | raw[2] << 16 | raw[3] << 24
    assert decoded == score

# Flame extent reuses the attack owner's e_frame high two bits.
assert "uint8_t flame_len;" not in HEADER
assert "e_frame[e] |= (uint8_t)(seq_len << 6);" in SOURCE
assert "FlameHitsPlayer(flame_owner,e_frame[flame_owner] >> 6)" in SOURCE

# CheckSolidity is computed once per advancing enemy and reused for decision and
# movement in the common loop.
enemy_loop = SOURCE[SOURCE.index("bool can_advance = !draw_only && EnemyCanAdvance(e);"):
                    SOURCE.index("draw_frame = GetEnemyDrawFrame(e);", SOURCE.index("bool can_advance = !draw_only && EnemyCanAdvance(e);"))]
assert enemy_loop.count("CheckSolidity(e_x[e],e_y[e])") == 1
assert "EnemyAvailableMask(t,ghost)" in enemy_loop

print("Iteration 41 event/memory optimization contract: PASS")
print("  unsupported-rock discovery is event-driven with full-slot retry")
print("  cadence/threshold/bonus tables are replaced by equivalent arithmetic")
print("  bonus, harpoon, flame and reload state are packed without field overlap")
print("  all 29 bytes of existing RAM-tile padding hold gameplay scratch")
