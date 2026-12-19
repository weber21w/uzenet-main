/*
 *  Directory listing functions
 *  Copyright (C) 2017 Sandor Zsuga (Jubatian)
 *
 *  This program is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  This program is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/


#include <avr/io.h>
#include "kernel/defines.h"
#include "include/uzenet_display.h"

.section .text
.global Graphics_Loading
; Every loading path uses the fallback palette and an otherwise empty screen.
; T and transfer registers survive, including the source flag/sector count.
Graphics_Loading:
#ifdef FAST_RX
	; loading_progress aliases the inactive browser's icon/highlight byte.
	sts loading_progress, r1
	sbi _SFR_IO_ADDR(GPIOR0), 7
	ret
#else
	rcall Graphics_ClearVRAM
#endif
.global Tileset_Load, Tileset_SD
; Row 7 stays zero from ClearRAM; only seven rows are stored per glyph.
; Self-contained fallback: E1 (SD/font unavailable), E2 (no SPI RAM).
; Reinitializes all tiles so a partial SD read cannot leave stale glyphs.
Tileset_Load:
	ldi   XL, lo8(tileset)
	ldi   XH, hi8(tileset)
	ldi   r24, lo8(TILESET_SIZE * 8 + 224)
	ldi   r25, hi8(TILESET_SIZE * 8 + 224)
	rcall ClearRAM
	ldi   r18, 0xFF
	sts   pal_fg, r18 ; Cleared line indices select white on black
	ldi   ZL, lo8(tileset_data)
	ldi   ZH, hi8(tileset_data)
font_fallback_glyph:
	; All three fallback glyphs occupy the same RAM page.
	lpm   XL, Z+
	ldi   XH, hi8(tileset + ('1' - 32) * 8)
	ldi   r19, 7
font_fallback_row:
	lpm   r0, Z+
	st    X+, r0
	dec   r19
	brne  font_fallback_row
	cpi   ZL, lo8(tileset_data_end) ; Fixed .tile section fits in one flash page
	brne  font_fallback_glyph
	; ClearRAM returned r24=0; the final comparison also set Z for failure.
	rjmp  font_progress

; Find root UZENET.UZE. Skip its header and padded 60 KiB program, then copy:
; 760 glyph bytes, 16 foreground colors, 16 backgrounds, 192 line indices.
; Remaining 40 bytes in its second sector are padding.
; Clobbers r2:r3, r6:r8 and Y; preserves r4:r5, r9:r17.
; r24=1 success or 0 with fallback restored.
; Z is set exactly when r24 is zero, including the Tileset_Load fallback.
Tileset_SD:
	ldi   r20, 1
	rcall Res_DIR_Font
	breq  font_sd_fail
	; A successful font-name match returns r20=0, selecting its cached cluster.
	rcall Res_FAT_Select_Cluster_list
	ldi   YL, 121          ; Theme is at file sector 121 (offset 0xF200)
font_sd_seek:
	rcall Res_FAT_Next_Sector
	brne  font_sd_fail
	dec   YL               ; FAT preserves Y; the copy pointer is set below
	brne  font_sd_seek
	ldi   YL, lo8(tileset)
	ldi   YH, hi8(tileset)
font_sd_sector:
	rcall Res_FAT_Read_Sector
	brne  font_sd_fail
	; Successful reads leave Z at buffer + 512. Reuse it for the copy.
	subi  ZH, 2
font_sd_copy:
	ld    r0, Z+
	st    Y+, r0
	cpi   YL, lo8(tileset + TILESET_SIZE * 8 + 224)
	brne  font_sd_source
	cpi   YH, hi8(tileset + TILESET_SIZE * 8 + 224)
	breq  font_sd_done
font_sd_source:
	cpi   ZH, hi8(res_sd_sector + 512) ; Page-aligned source, exact sector end
	brne  font_sd_copy
	rcall Res_FAT_Next_Sector
	breq  font_sd_sector
font_sd_fail:
	rjmp  Tileset_Load
font_sd_done:
	inc   r24              ; Last FAT read returned zero; also set the status flags
font_progress:
#ifdef TEXTURED_BAR
	ldi   r18, 23
	sts   bar_row, r18
	ldi   XL, lo8(progress_tile)
	ldi   XH, hi8(progress_tile)
	ldi   r18, 16
1:
	st    X+, r1
	dec   r18
	brne  1b
	tst   r24              ; Restore SD-font success after clearing bar patterns.
#endif
#ifndef FAST_RX
	; Reserve the progress scanline and palette entry 15.
	; Empty VRAM is white; tile 123 overlays six red pixels. Works without SD.
	ldi   r18, 0xFF
	sts   progress_tile + 7, r18
	sts   pal_bg + 15, r18
	sts   linecol + BL6_PROGRESS_LINE, r18
	ldi   r18, 0x07
	sts   pal_fg + 15, r18
#endif
	ret

.section .tile
tileset_data:
	.byte lo8(tileset + ('E' - 32) * 8), 0xF8, 0x80, 0x80, 0xF0, 0x80, 0x80, 0xF8
	.byte lo8(tileset + ('1' - 32) * 8), 0x10, 0x30, 0x70, 0xD0, 0x10, 0x10, 0x78
	.byte lo8(tileset + ('2' - 32) * 8), 0x70, 0x98, 0x18, 0x30, 0x60, 0xC0, 0xF8
tileset_data_end:
.balign 2
