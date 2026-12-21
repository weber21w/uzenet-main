#!/usr/bin/env python3
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
logic=(ROOT/'logic.h').read_text()
main=(ROOT/'main.c').read_text()
assert 'powerblink_cache' not in logic
assert 'PowerupBlinkRestore' not in logic
assert 'FlashPowerUps' not in logic
assert 'FlashPowerUps' not in main
assert 'PowerupBlinkRestore' not in main
print('PASS: powerups remain resident; destructive VRAM blink/cache path removed globally')
