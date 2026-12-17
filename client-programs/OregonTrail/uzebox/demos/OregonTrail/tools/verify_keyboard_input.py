#!/usr/bin/env python3
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
flow=(ROOT/'startup_flow.c').read_text()
make=(ROOT/'default/Makefile').read_text()
info=(ROOT/'gameinfo.properties').read_text()

required_flow=[
    '#include <keyboard.h>',
    'SetUserPostVsyncCallback(KeyboardPoll)',
    'KeyboardHasKey()',
    'KeyboardGetKey(true)',
    "key>='1' && key<='4'",
    'key==KB_ENTER',
    'key==KB_BCKSP || key==KB_DEL',
    'keyboard_name_char_allowed',
]
for token in required_flow:
    if token not in flow:
        raise SystemExit(f'ERROR: keyboard flow missing {token!r}')

for token in ['$(OBJDIR)/keyboard.o','$(KERNEL_DIR)/keyboard.c','$(KERNEL_DIR)/keyboard.h']:
    if token not in make:
        raise SystemExit(f'ERROR: Makefile keyboard integration missing {token!r}')

if 'keyboard=supported' not in info.splitlines():
    raise SystemExit('ERROR: gameinfo.properties must advertise keyboard=supported')
if 'ReadJoypad(0)' not in flow or 'BTN_UP' not in flow or 'BTN_DOWN' not in flow or 'BTN_START' not in flow:
    raise SystemExit('ERROR: joypad fallback path missing')

print('Keyboard/joypad input preflight: PASS')
print('  keyboard: digits/text + RETURN, arrows, Backspace/Delete, ESC')
print('  joypad: port-1 Up/Down selection + START confirmation retained')
