#!/usr/bin/env python3
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
MENU = (ROOT / "Menu.c").read_text()

assert "input & (INPUT_LEFT | INPUT_RIGHT)" in MENU
assert "Sound_SetSfxEnabled(!Sound_IsSfxEnabled());" in MENU
assert "Sound_SetMusicEnabled(!Sound_IsMusicEnabled());" in MENU
assert "Sound_SetSfxEnabled((input & INPUT_RIGHT) != 0);" not in MENU
assert "Sound_SetMusicEnabled((input & INPUT_RIGHT) != 0);" not in MENU

print("title audio toggle regression: PASS")
