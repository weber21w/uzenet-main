#!/usr/bin/env python3
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
game = (ROOT / 'Game.c').read_text()
menu = (ROOT / 'Menu.c').read_text()
make = (ROOT / 'default' / 'Makefile').read_text()
mouse = (ROOT / 'SuperMouse.c').read_text()
enemy = (ROOT / 'Enemy.c').read_text()

assert 'WITH_FPS_COUNTER ?= 0' in make
assert '-DWITH_FPS_COUNTER=$(WITH_FPS_COUNTER)' in make
assert '#if WITH_FPS_COUNTER' in game
assert 'PSTR("FPS"), 0, 96' in game
assert 'Game_FpsTrack(wasGameplay, renderedGameplay, frameVsyncs);' in game
assert 'Game_fpsVsyncs >= 60U' in game
assert 'PSTR("FPS:")' not in menu
assert 'Game_SetFpsEnabled' not in menu and 'Game_IsFpsEnabled' not in menu
assert 'INPUT_MOUSE_SENS_MIN 1U' in (ROOT / 'Screen.h').read_text()
assert 'INPUT_MOUSE_SENS_MAX 8U' in (ROOT / 'Screen.h').read_text()
assert 'INPUT_MOUSE_SENS_DEFAULT 4U' in (ROOT / 'Screen.h').read_text()
assert 'magnitude != 0U' in mouse
assert 'SUPER_MOUSE_MIN_MAGNITUDE' not in mouse
assert '!Pvs_TestCell(' not in enemy
print('compile-time FPS + pause mouse sensitivity + directional-PVS AI isolation OK')
