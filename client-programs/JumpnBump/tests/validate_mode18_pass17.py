#!/usr/bin/env python3
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
mk=(ROOT/'default'/'Makefile').read_text()
h=(ROOT/'rcproam_spivram_mode.h').read_text()
c=(ROOT/'rcproam_spivram_mode.c').read_text()
game=(ROOT/'JumpnBump.c').read_text()
asm=(ROOT/'videoModeRcProAm'/'videoModeRcProAmSpiVram.s').read_text()
inc=(ROOT/'data'/'mode18_exact_bg.inc').read_text()

assert 'M18_ROW_VRAM16 ?= 1' in mk
assert '-DM18_ROW_VRAM16=$(M18_ROW_VRAM16)' in mk
assert '#define M18_EXACT_RAW_SPI_BASE 0x6000UL' in h
for token in (
    '#define JNB_EXACT_BG_WIDTH 44',
    '#define JNB_EXACT_BG_HEIGHT 32',
    '#define JNB_EXACT_BG_TILE_COUNT 820',
    '#define JNB_EXACT_BG_ROW_COUNT 2872',  # Pass 22: +51 spring-frame rows
    '#define JNB_EXACT_SOURCE_LINES 264',
    '#define JNB_EXACT_ROW_VRAM_BYTES 23232',
    '#define JNB_EXACT_RAW_PIXELS_BYTES 92928',
): assert token in inc, token
assert 'jnb_exact_row_pixels' in inc
assert 'jnb_exact_tilemap_packed' in inc
assert 'jnb_exact_tilerows_packed' in inc
assert 'static u16 jnb_exact_decode_emit(u8 emit_pixels)' in game
assert 'M18_EXACT_RAW_SPI_BASE' in game
assert game.count('jnb_exact_decode_emit(') >= 3
assert '#if M18_ROW_VRAM16' in c
assert 'first_py' in c and 'py_count' in c
assert 'M18_EXACT_RAW_SPI_BASE' in c
assert '#if M18_ROW_VRAM16' in asm
for token in ('in   r10,SPD_IO','in   r11,SPD_IO','movw ZL,r10','.Lf_rom_p0:'):
    assert token in asm, token
print('Mode 18 Pass 17 exact full-detail background representation: PASS')
