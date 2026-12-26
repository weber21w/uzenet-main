#!/usr/bin/env python3
"""Regression for Pass 61 BASE-safe title-loop attract timeout."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SOURCE = (ROOT / "TowerOfRubble.c").read_text()
STATUS = (ROOT / "BUILD_STATUS.md").read_text()


def require(cond, msg):
    if not cond:
        raise SystemExit(f"FAIL: {msg}")


require("#if TOR_BUILD_EX\n#define TOR_TITLE_MUSIC_FRAMES" in SOURCE,
        "EX title timeout should stay under TOR_BUILD_EX")
require("TOR_ADPCM_TITLE_BYTES*TOR_ADPCM_SAMPLES_PER_BYTE" in SOURCE,
        "EX title timeout should still be derived from ADPCM length")
require("#else\n#define TOR_TITLE_MUSIC_FRAMES ((u16)990U)\n#endif" in SOURCE,
        "BASE build should use a fixed BASE-safe title-loop fallback")
require("TOR_ATTRACT_TIMEOUT_FRAMES ((u16)(TOR_TITLE_MUSIC_FRAMES*3U))" in SOURCE,
        "attract timeout should still be three title loops")
require("Pass 61" in STATUS and "BASE-safe" in STATUS,
        "BUILD_STATUS.md should document the BASE-safe compile fix")

print("PASS: BASE-safe title attract timeout guard")
