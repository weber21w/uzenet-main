#!/usr/bin/env python3
"""Contracts for the iteration 43 Mode 13 RAM-tile granularity fix."""
from __future__ import annotations

import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MAKEFILE = (ROOT / "default/Makefile").read_text()
HEADER = (ROOT / "dd_defines.h").read_text()
VALIDATOR = (ROOT / "tools/validate_graphics_contract.py").read_text()
REPORT = (ROOT / "tools/report_mode13_asset_banks.py").read_text()

match = re.search(r"-DRAM_TILES_COUNT=(\d+)", MAKEFILE)
assert match is not None
ram_tiles = int(match.group(1))

# 56 is the smallest Mode 13-valid allocation that does not reduce the
# compositor capacity intended by the old (invalid) 53-tile setting.
assert ram_tiles == 56
assert ram_tiles % 8 == 0
assert ram_tiles >= 53
assert (ram_tiles - 8) < 53

# Fail early in both the C translation unit and project-side validators rather
# than reaching videoMode13core.s with an obscure assembler failure.
assert "#if (RAM_TILES_COUNT & 7) != 0" in HEADER
assert "RAM_TILES_COUNT must be a multiple of 8 for Mode 13" in HEADER
assert "(ram_tiles & 7) == 0" in VALIDATOR
assert "ram_tiles & 7" in REPORT

# Hall-of-Fame/gameplay scratch still occupies exactly the final two RAM tiles.
RAM_TILE_BYTES = 32
HIGH_SCORE_TEMP_ENTRIES = 7
HIGH_SCORE_ENTRY_BYTES = 5
scratch_bytes = HIGH_SCORE_TEMP_ENTRIES * HIGH_SCORE_ENTRY_BYTES
scratch_tiles = (scratch_bytes + RAM_TILE_BYTES - 1) // RAM_TILE_BYTES
assert scratch_tiles == 2
high_score_base = (ram_tiles - scratch_tiles) * RAM_TILE_BYTES
assert high_score_base == 54 * RAM_TILE_BYTES
assert high_score_base + scratch_tiles * RAM_TILE_BYTES == ram_tiles * RAM_TILE_BYTES

print("Iteration 43 Mode 13 RAM-tile multiple contract: PASS")
print("  RAM_TILES_COUNT=56 is divisible by eight and preserves >=53-tile headroom")
print("  source and validation tools reject invalid granularity early")
print("  scratch storage remains inside the final two RAM tiles")
