#!/usr/bin/env python3
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
src=(ROOT/'input/uos_input.c').read_text()
hdr=(ROOT/'input/uos_input.h').read_text()
cur=(ROOT/'cursor.c').read_text()
main=(ROOT/'main.c').read_text()
mk=(ROOT/'default/Makefile').read_text()

# Pass 29 intentionally has exactly one desktop input class: ordinary joypad.
assert src.count('for(i=0;i<8+1;i++) UOS_WAIT_200NS();')==1
assert src.count('for(j=0;j<33+1;j++) UOS_WAIT_200NS();')==1
assert '#define UOS_WAIT_200NS() asm volatile("lpm\\n\\tlpm\\n\\t")' in src
assert 'joypadsConnectionStatus=conn;' in src
assert '-DCONTROLLERS_VSYNC_READ=0' in mk
assert 'keyboard.o' not in mk
assert 'KeyboardPoll' not in src and 'UOS_MOUSE' not in src
assert 'SNES_MOUSE' not in mk
assert 'if(pad&BTN_A) out->buttons|=UOS_POINTER_PRIMARY;' in src
assert 'if(pad&BTN_B) out->buttons|=UOS_POINTER_SECONDARY;' in src
assert '(pad&(BTN_START|BTN_SELECT))==(BTN_START|BTN_SELECT)' in src
assert 'UOS_INPUT_JOYPAD' in hdr and 'UOS_INPUT_MOUSE' not in hdr and 'UOS_INPUT_KEYBOARD' not in hdr

# CUzeBox compatibility: completed 16-bit words are authoritative. The old
# pre-LATCH connection probe is retained only as status metadata, never as a
# gate that can zero an emulated controller word.
assert 'pad=raw_word[0] ? raw_word[0] : raw_word[1];' in src
assert 'if(!(conn&1u)) p0=0' not in src and 'if(!(conn&2u)) p1=0' not in src
assert 'uint16_t raw;' in hdr and 'uint16_t raw_pressed;' in hdr
assert 'out->raw_pressed=(uint16_t)(out->raw & (uint16_t)~old_raw);' in src

# Compact cursor contract is unchanged.
assert '#define CURSOR_MAX_BYTES 2' in cur
assert '#define CURSOR_W 8' in cur and '#define CURSOR_H 10' in cur
assert 'under[CURSOR_H][CURSOR_MAX_BYTES]' in cur
assert 'uint16_t word,shape,white;' in cur
assert 'word|=shape;' in cur and 'word&=(uint16_t)~white;' in cur
assert 'count=(uint8_t)(shift ? 2u : 1u);' in cur
assert 'UosCursorHide();' in cur and 'UosCursorShow();' in cur
assert 'if(!UosWindowServerBusy()) UosCursorService(&pointer);' in main

print('PASS: UNOS pass29 CUzeBox joypad + compact cursor contract')
print('  D-pad: cursor; A/B: primary/secondary; Start+Select: system')
print('  controller word is not gated by CUzeBox-incompatible idle-line detection')
print('  raw edge word exposed to window server for focused-app face-button controls')
