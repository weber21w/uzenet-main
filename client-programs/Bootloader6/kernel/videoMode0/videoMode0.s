/*
 *  Uzebox Kernel - Mode 0 (Bootloader)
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
 *
 *  Uzebox is a reserved trade mark
*/

;*****************************************************************************
; Video Mode 0 Rasterizer and Functions
;*****************************************************************************
;
; Spec
; ----
; Type:         Tile-based
; Cycles/Pixel: 6
; Tile Width:   6
; Tile Height:  8
; Resolution:   228x192 pixels
; Sprites:      No
; Scrolling:    No
;
; Description
; -----------
; 1bpp RAM tiles with SD-loaded foreground/background scanline colors.
;
;*****************************************************************************


.global vram
.global tileset
.global icon_valid
.global pal_fg, pal_bg, linecol
.global progress_tile
.global ClearVram
.global SetFont
.global SetTile


#define CENTER_ADJUSTMENT 9
#define PIXOUT VIDEO_PORT


.section .bss

; Zero hides icon and selection. Otherwise holds 184 - 8 * selected page row.
#ifdef FAST_RX
; Loading dispatch bypasses this renderer. Reuse its private UI byte for
; bar width; Graphics_ClearVRAM clears it before returning to the browser.
.global loading_progress
loading_progress:
#endif
icon_valid:
	.space 1
; Seven bytes here align both 16-color palettes. The following UART ring
; already needs 64-byte alignment, so this consumes its existing padding.
.balign 8
vram:
	.space VRAM_SIZE
tileset:
	.space TILESET_SIZE * 8
; Contiguous with the glyphs: one 984-byte SD resource copy initializes all.
pal_fg:
	.space 16
pal_bg:
	.space 16
linecol:
	.space 192
; Tile 123 lies just after the SD font/theme. These eight bytes fit the
; padding before the UART ring; only its final scanline is ever set.
progress_tile:
#ifdef TEXTURED_BAR
	.space 16             ; Filled and empty progress textures (tiles 123/124)
#else
	.space 8
#endif
.if (progress_tile - tileset) != (123 * 8)
.error "progress glyph must remain at tile 123"
.endif
.section .text


sub_video_mode0:

	; Waste line to align with next hsync in render function

#ifdef FAST_RX
	rcall joypad_delay     ; 775 cycles including RCALL; shared exact delay
	WAIT_ZL 535
#else
	WAIT  r19,     1309 ; Compensate color-pointer setup, highlight and lookup
#endif

	; Prepare first scanline

	ldi   XL,      lo8(vram)
	ldi   XH,      hi8(vram)
	ldi   YL,      lo8(res_sd_sector + 0x4E)
	ldi   YH,      hi8(res_sd_sector + 0x4E)
	ldi   ZL,      lo8(linecol)
	ldi   ZH,      hi8(linecol)
	movw  r12,     ZL
	lds   r11,     icon_valid
	ldi   r18,     FRAME_LINES
	mov   r10,     r18
	ldi   r22,     TILE_HEIGHT ; Size of a tile
	ldi   r23,     0       ; Line counter within tile



next_tile_line:

	; Low nibble selects background, high nibble foreground (23 cycles).
	; Y remains the icon pointer; r13:r12 advances once per active line.
	movw  ZL,      r12
	ld    r18,     Z+
	movw  r12,     ZL
	; Override eight selected scanlines with theme palette pair 1.
	; Both paths take five cycles; a zero icon_valid never matches.
	mov   r24,     r11
	sub   r24,     r10
	cpi   r24,     8
	brsh  1f
	ldi   r18,     0x11
1:
	mov   ZL,      r18
	andi  ZL,      0x0F
	ori   ZL,      lo8(pal_bg)
	ldi   ZH,      hi8(pal_bg)
	ld    r16,     Z
	mov   r17,     r16
	mov   ZL,      r18
	swap  ZL
	andi  ZL,      0x0F
	ori   ZL,      lo8(pal_fg)
#ifndef FAST_RX
	ldi   ZH,      hi8(pal_fg)
#endif
	; Both palettes share a page (checked at link verification).
	ld    r18,     Z

	; Prepare tileset

	ldi   r20,     lo8(tileset)
	ldi   r21,     hi8(tileset)
	add   r20,     r23     ; Eight-byte alignment means row 0..7 cannot carry

	; Prepare for scanline

	ldi   r19,     SCREEN_TILES_H + 1
	clr   r2
	clr   r3
	movw  r4,      r2
	movw  r6,      r2

	; Next Hsync

	rcall hsync_pulse

	; Rows 18 and 19 start with the header icon, followed by text at column 4.
	; Branch paths retain the original porch/pixel/scanline duration.
	mov   r24,     r10
	subi  r24,     33      ; Remaining lines 33..48: active rows 144..159
	cpi   r24,     16
	brsh  icon_text_top
	tst   r11
	breq  icon_text_wait
#ifdef FAST_RX
	WAIT_ZL 179
#else
	WAIT  ZL,      179
#endif
	ldi   r24,     16
icon_pixels:
	ld    r0,      Y+
	out   PIXOUT,  r0
	dec   r24
	brne  icon_pixels
	rjmp  .
	nop
	out   PIXOUT,  r16 ; Icon-to-text gap follows this line's background
	WAIT  ZL,      3
	movw  r2,      r16
	movw  r4,      r16
	movw  r6,      r16
	adiw  XL,      4
	ldi   r19,     SCREEN_TILES_H - 3
	rjmp  sc_loop
icon_text_top:
	WAIT  ZL,      2
icon_text_wait:
#ifdef FAST_RX
	WAIT_ZL HSYNC_USABLE_CYCLES - AUDIO_OUT_HSYNC_CYCLES + ((40 - SCREEN_TILES_H) * 18) + CENTER_ADJUSTMENT - 7
#else
	WAIT  ZL,      HSYNC_USABLE_CYCLES - AUDIO_OUT_HSYNC_CYCLES + ((40 - SCREEN_TILES_H) * 18) + CENTER_ADJUSTMENT - 7
#endif

	; Enter scanline loop (beginning with a "dummy" tile)

sc_loop:
	out   PIXOUT,  r2
	ld    r0,      X+
	mul   r0,      r22     ; 8: Size of a single tile
	add   r0,      r20
	out   PIXOUT,  r3
	adc   r1,      r21     ; r21:r20: Tileset base + Row select
	movw  ZL,      r0
	ld    r0,      Z
	dec   r19              ; Count of tiles left in r19 (+1)
	out   PIXOUT,  r4
	rjmp  .
	movw  r2,      r16     ; Bg. color in r17 and r16
	sbrc  r0,      7
	mov   r2,      r18     ; Fg. color in r18
	out   PIXOUT,  r5
	sbrc  r0,      6
	mov   r3,      r18     ; Fg. color in r18
	movw  r4,      r16     ; Bg. color in r17 and r16
	sbrc  r0,      5
	mov   r4,      r18     ; Fg. color in r18
	out   PIXOUT,  r6
	sbrc  r0,      4
	mov   r5,      r18     ; Fg. color in r18
	movw  r8,      r16     ; Bg. color in r17 and r16
	sbrc  r0,      3
	mov   r8,      r18     ; Fg. color in r18
	out   PIXOUT,  r7
	sbrc  r0,      2
	mov   r9,      r18     ; Fg. color in r18
	movw  r6,      r8
	brne  sc_loop
	clr   r2               ; End of line
	out   PIXOUT,  r2
	sbiw  XL,      SCREEN_TILES_H + 1

scanline_done:
	; Scanline done, check end of frame

#ifdef FAST_RX
	WAIT_ZL 40 + ((40 - SCREEN_TILES_H) * 18) - CENTER_ADJUSTMENT
#else
	WAIT  r19,     39 + ((40 - SCREEN_TILES_H) * 18) - CENTER_ADJUSTMENT
#endif

	dec   r10
	breq  frame_end

	inc   r23              ; Increment line counter within tile
	cpi   r23,     TILE_HEIGHT ; Last line of tile?
	brne  no_next_row
	clr   r23
	adiw  XL,      SCREEN_TILES_H
	rjmp  next_tile_line
no_next_row:
	rjmp  .-4

frame_end:

#ifdef FAST_RX
	WAIT_ZL 37
#else
	WAIT  r19,     38 ; Final line has no following color lookup/highlight
#endif

	rcall hsync_pulse

	; The unused field toggle is omitted; foreground waits on bit 6.
	sbi   _SFR_IO_ADDR(GPIOR0), 6

	; Clear only OCF1A using the 644P's bit-addressable timer flag register.
	; All visible edges are complete; return one cycle earlier.
	sbi   _SFR_IO_ADDR(TIFR1), OCF1A

	ret



;***********************************
; CLEAR VRAM
; Fill the screen with the specified tile
; C-callable
;************************************
.section .text.ClearVram
ClearVram:

	ldi   ZL,      lo8(VRAM_SIZE)
	ldi   ZH,      hi8(VRAM_SIZE)
	ldi   XL,      lo8(vram)
	ldi   XH,      hi8(vram)
	clr   r1

ClearVram_loop:

	st    X+,      r1
	sbiw  ZL,      1
	brne  ClearVram_loop

	ret



;***********************************
; SET FONT TILE
; C-callable
; Inputs:
;     r24: X pos (8 bit)
;     r22: Y pos (8 bit)
;     r20: Font tile No (8 bit)
;************************************
.section .text.SetFont
SetFont:

	clr   r25
	ldi   r21,     VRAM_TILES_H
	mul   r22,     r21     ; Calculate Y line addr in vram
	add   r0,      r24     ; Add X offset
	adc   r1,      r25
	ldi   XL,      lo8(vram)
	ldi   XH,      hi8(vram)
	add   XL,      r0
	adc   XH,      r1
	st    X,       r20
	clr   r1
	ret



;***********************************
; SET TILE
; C-callable
; Inputs:
;     r24: X pos (8 bit)
;     r22: Y pos (8 bit)
; r21:r20: Tile No (16 bit)
;************************************
.section .text.SetTile
SetTile:

	jmp   SetFont
