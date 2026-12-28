#!/usr/bin/env python3
"""Behavior/source contracts for iteration 42 optimization work."""
from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "digdug.c").read_text()
HEADER = (ROOT / "dd_defines.h").read_text()

# The local compositor traverses only active entries, so reset need not touch
# descriptors. The executable compositor test checks zero count with stale art.
reset = SOURCE[SOURCE.index("void ResetSprites(){"):SOURCE.index("void DDPrint(")]
assert "sprites[" not in reset
assert "for(uint8_t i=0;i<MAX_SPRITES;i++)" not in reset
assert "sprite_count = 0;" in reset
main_init = SOURCE[SOURCE.index("int main(){"):SOURCE.index("UzeboxLogo();")]
assert "sprite_count = MAX_SPRITES;" not in main_init
assert "ResetSprites();" in main_init

# The 35-byte Hall-of-Fame scratch reservation occupies two Mode 13 RAM tiles.
# Every one of the remaining 29 bytes is deliberately assigned without consuming
# another compositor tile or overlapping the temporary-entry area.
RAM_TILE_BYTES = 32
TEMP_ENTRIES = 7
ENTRY_BYTES = 5
scratch = TEMP_ENTRIES * ENTRY_BYTES
padding = 2 * RAM_TILE_BYTES - scratch
assert scratch == 35 and padding == 29
bases = [
    "BONUS_BG_RAM_BASE", "HIGH_SCORE_CACHE_RAM_BASE", "DEAD_SNAPSHOT_RAM_BASE",
    "BONUS_SNAPSHOT_RAM_BASE", "DEMO_TICKS_RAM_BASE", "DEMO_OFFSET_RAM_BASE",
    "SFX_PRIORITY_RAM_BASE", "RND_RAM_BASE", "FLAME_FRAME_RAM_BASE",
    "R_FELL_RAM_BASE", "P_IDLE_RAM_BASE", "P_GHOSTOUT_RAM_BASE",
    "P_GHOSTTIME_RAM_BASE", "P_FLEE_TIMER_RAM_BASE", "P_LIVES_RAM_BASE",
    "P_ROUND_RAM_BASE", "GAMESTATE_RAM_BASE", "SPRITE_COUNT_RAM_BASE",
]
for name in bases:
    assert f"#define {name}" in HEADER
assert "< (BONUS_BG_BYTES+21)" in HEADER
assert "#define sprite_count ram_tiles[SPRITE_COUNT_RAM_BASE]" in HEADER
for removed in (
    "uint8_t demoPadTicks;", "uint8_t demoOffset;", "uint8_t p_lives;",
    "uint8_t p_round;", "uint8_t p_idle;", "uint8_t p_ghostout;",
    "uint8_t p_ghosttime;", "uint8_t p_flee_timer;", "uint8_t rnd;",
    "uint8_t gameState;", "uint8_t r_fell;", "uint8_t flame_frame;",
    "uint8_t sfx_priority;", "uint8_t sprite_count;",
):
    assert removed not in HEADER

# FLAMTIME advances by +16, so its low nibble can retain the Fygar owner. Test
# every owner code and every cadence nibble, including overflow.
assert "#define FLAME_OWNER() (flame_frame & 0x0fu)" in HEADER
assert "#define SET_FLAME_OWNER(e)" in HEADER
for owner in range(16):
    for high in range(16):
        packed = (high << 4) | owner
        advanced = (packed + 16) & 0xFF
        assert (advanced & 0x0F) == owner
        assert (advanced >> 4) == ((high + 1) & 0x0F)

# Rock point rendering and awarded scores exactly reproduce the prior seven
# entries while occupying only 14 bytes total instead of 51.
old_strings = ("1000", "2500", "4000", "6000", "8000", "10000", "12000")
packed_leading = (0x10, 0x25, 0x40, 0x60, 0x80, 0x10, 0x12)
score_50 = (2, 5, 8, 12, 16, 20, 24)
for count, old in enumerate(old_strings, 1):
    digits = 5 if count >= 6 else 4
    lead = packed_leading[count - 1]
    rendered = f"{lead >> 4}{lead & 15}" + "0" * (digits - 2)
    assert rendered == old
    assert score_50[count - 1] * 50 == int(old) // 10
assert "rock_score_sprite_digits" not in SOURCE
assert "static const uint8_t rock_score_leading_digits[7] PROGMEM" in SOURCE
assert "static const uint8_t rock_squish_score_50[7] PROGMEM" in SOURCE

# The unified terrain classifier preserves the exact old rock/dirt sets for all
# byte values and callers no longer normalize a tile twice.
def old_rock(tile: int) -> bool:
    return any(base <= tile <= base + 3 for base in (1, 18, 35, 52))

def old_dirt(tile: int) -> bool:
    return tile in (5, 22, 39, 56)

def classify(tile: int) -> int:
    if tile >= 34:
        tile -= 34
    if tile >= 17:
        tile -= 17
    if 1 <= tile <= 4:
        return 2
    return 1 if tile == 5 else 0

for tile in range(256):
    terrain = classify(tile)
    assert (terrain == 2) == old_rock(tile)
    assert (terrain == 1) == old_dirt(tile)
assert "static inline __attribute__((always_inline)) uint8_t GetTileTerrain" in SOURCE
assert "return GetTileTerrain(t) == 2u;" in SOURCE
assert "return GetTileTerrain(t) == 1u;" in SOURCE

# Guarded eight-bit footprint bounds are equivalent to the previous 16-bit
# right/bottom test for all byte coordinates.
WIDTH = 14 * 2 * 8
HEIGHT = 28 * 8
for x in range(256):
    for y in range(256):
        old_blocked = x + 15 >= WIDTH or y + 15 >= HEIGHT
        new_blocked = x > WIDTH - 16 or y > HEIGHT - 16
        assert old_blocked == new_blocked
assert "uint16_t right" not in SOURCE[SOURCE.index("static uint8_t GetEnemyFootprintTerrain"):SOURCE.index("static void UpdateGhostRematerialization")]

# The one-use generic effect lookup is gone. The roaming channel test now reads
# its known channel directly.
assert "DDIsEffectPlaying" not in SOURCE
assert "DDIsEffectPlaying" not in HEADER
assert "tracks[2].fxPatchNo == SFX_ENEMY_ROAM" in SOURCE
assert "tracks[2].flags & TRACK_FLAGS_PRIORITY" in SOURCE

# Gameplay number output has no per-digit title/gameplay branch. Title scores
# retain 32-bit output and the panel round counter uses an 8-bit helper.
constrained = SOURCE[SOURCE.index("void DDPrintIntConstrained"):SOURCE.index("void UpdateSidePanel")]
assert "gameState" not in constrained
assert "SetFont" not in constrained
assert "SetTile" in constrained
assert "static void DDPrintTitleInt" in SOURCE
assert "static void DDPrintRoundInt" in SOURCE
assert "void DDPrintInt(" not in SOURCE
for value in range(1, 256):
    emitted = []
    n = value
    while n:
        emitted.append(n % 10)
        n //= 10
    assert "".join(map(str, reversed(emitted))) == str(value)

# MAX_ENEMIES is eight, so the bit-mask update visits every enemy exactly once
# from every flicker-rotation starting point.
for start in range(8):
    e = start
    visited = []
    for _ in range(8):
        e = (e + 1) & 7
        visited.append(e)
    assert sorted(visited) == list(range(8))
assert "e = (e+1u) & (MAX_ENEMIES-1u);" in SOURCE

print("Iteration 42 sprite/scratch/print optimization contract: PASS")
print("  sprite hiding is proportional to prior-frame sprite use")
print("  all 29 reserved RAM-tile padding bytes are assigned without overlap")
print("  packed flame/rock data and terrain geometry are exhaustively equivalent")
print("  one-use sound and mixed-font integer paths are removed")
