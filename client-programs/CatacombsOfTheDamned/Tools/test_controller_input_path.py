#!/usr/bin/env python3
from pathlib import Path
root = Path(__file__).resolve().parents[1]
s = (root / 'LinkChat.c').read_text()
needle = '''if(!LinkChat_IsAvailable() || !Game_IsSerialMultiplayer())\n\t\treturn;\n\n\tKeyboardPoll();'''
assert needle in s, 'KeyboardPoll must be gated behind active link chat'

screen = (root / 'Screen.c').read_text()
assert 'if(joy & (BTN_B | BTN_Y))' in screen, 'Screen.c: BTN_Y must map to the shoot action'
assert 'void Input_Poll(void)' in screen
assert 'JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);' in screen
assert 'for(i = 0; i < 9; i++)' in screen
assert 'for(j = 0; j < 34; j++)' in screen
assert 'ReadJoypad(' not in screen and 'ReadJoypadExt(' not in screen
g = (root / 'Game.c').read_text()
makefile = (root / 'default' / 'Makefile').read_text()
assert '-DCONTROLLERS_VSYNC_READ=0' in makefile
assert 'SNES_MOUSE' not in makefile
assert g.count('Input_Poll();') >= 2
assert 'rawLocalInput = Input_ReadLocalGameplay(&joy, &rawLocalTurn);' in g
assert g.index('rawLocalInput = Input_ReadLocalGameplay(&joy, &rawLocalTurn);') < g.index('LinkChat_Tick();'), 'controller sample must precede keyboard polling'
assert 'Input_SelectJoypadReport' in screen
assert 'Input_controlMode != INPUT_CONTROL_SUPER_MOUSE' in screen
assert 'input |= INPUT_STRAFE_LEFT;' in screen and 'input |= INPUT_STRAFE_RIGHT;' in screen
assert 'if(Game_showMinimap && Map_HasSeenStorage())' in g
assert 'LinkChat_Tick();' in g
assert 'if(Game_showMinimap)\n\t\tlocalInput &= (uint8_t)~(INPUT_STRAFE_LEFT | INPUT_STRAFE_RIGHT);' in g
print('controller input path audit OK')
