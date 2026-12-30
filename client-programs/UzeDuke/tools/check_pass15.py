#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
s=(root/'UzeDuke.c').read_text()
m=(root/'default'/'Makefile').read_text()
assert 'KEYBOARD ?= 0' in m
assert '-DWITH_KEYBOARD=0 -DWITH_LINK_CHAT=0' in m
assert 'SerialLink.o NetworkWorkspace.o $(KEYBOARD_OBJECT)' in m
assert 'KeyboardPoll();' in s and '#if WITH_KEYBOARD' in s
# Default build must not add keyboard.o directly to OBJECTS.
objects=m[m.index('OBJECTS ='):m.index('LINKONLYOBJECTS =')]
assert 'keyboard.o' not in objects
# Mouse path remains active and vertical aim remains mouse-only.
assert 'pad=doom_poll_controller();' in s
assert 'doom_adjust_view_shear((int16_t)-mouse_dy*DOOM_LOOK_MOUSE_QUARTERS);' in s
assert '#define DOOM_GAME_VSYNC_TICKS 2u' in s
print('PASS: keyboard/chat default-off build path, joypad/Super Mouse retained')
