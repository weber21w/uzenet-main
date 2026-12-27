;
; Uzebox Kernel - Video Mode 74 scanline loop
; Copyright (C) 2015 Sandor Zsuga (Jubatian)
;
; -----
;
; This program is free software: you can redistribute it and/or modify
; it under the terms of the GNU General Public License as published by
; the Free Software Foundation, either version 3 of the License, or
; (at your option) any later version.
;
; This program is distributed in the hope that it will be useful,
; but WITHOUT ANY WARRANTY; without even the implied warranty of
; MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
; GNU General Public License for more details.
;
; You should have received a copy of the GNU General Public License
; along with this program.  If not, see <http://www.gnu.org/licenses/>.
;
; Uzebox is a reserved trade mark
;
; -----
;
; For usage notes and related see the main comments. The entry point is at
; m74_scloop.
;



;
; Audio notes and cycles remaining:
;
;             AUDIO_OUT_HSYNC_CYCLES  Rem.Cycles  Rem.Blank
;
; 5CH + UART: .................. 258 ...... 1541 ...... 197
; 5CH ......: .................. 212 ...... 1587 ...... 243
; 4CH + UART: .................. 213 ...... 1586 ...... 242
; 4CH ......: .................. 167 ...... 1632 ...... 288
;
; Rem.Cycles are with the use of hsync_pulse
;



;
; hsync_pulse notes:
;
; It takes 18 + 3 (rcall) cycles without the audio. Its first four
; instructions (and the 3 cycles of rcall) matters. The sync_pulse variable
; may be skipped altogether for the scanline loop if it is fixed afterwards.
;
; In total so 3 + 2 + 9 = 14 cycles can be gained by dropping it, to do its
; job directly.
;



.section .text



;
; Core tile output loop.
;
; r0, r1: Temp
; r2, r3, r4, r5, r6, r7, r8, r9: Preloaded pixels for the tile
; r10: ROM 4bpp tiles 0x00 - 0x3F, offset high (Or - 0x7F in others)
; r11: ROM 4bpp tiles 0x40 - 0x7F, offset high (Or pixel 1 color in 1bpp)
; r12: ROM 4bpp tiles 0x80 - 0xBF, offset high, adjusted for muls
; r13: Row selection offset (For 4bpp tiles only)
; r18: Remaining pixels - 8. After the line, also for the last partial tile.
; r19: Mode for tiles 0x00 - 0x7F:
;      0: ROM 4bpp tiles
;      1: Flat tiles
;      4: 8px wide 1bpp ROM tiles
;      5: 8px wide 1bpp RAM tiles
;      6: 6px wide 1bpp ROM tiles
;      7: 6px wide 1bpp ROM tiles with Attributes
; r21: RAM 4bpp tiles 0xC0 - 0xFF, offset high, adjusted for muls
; r23: 1bpp tile index offset
; r24: Pixel 0 color in 1bpp / attribute mode
; r25: 32 (for tile offset multiplication) (1bpp uses it for px. 0 color)
; X: Palette (only XH loaded, XL is from color)
; Y: Palette (only YH loaded, YL is from color)
; Z: Tile data loading
; Stack: VRAM offset
; r14, r15, r16, r17, r20, r22: Unused
;
; r18: At end, 0xF8 - 0xFF may be in this reg (if used correctly). This
;      indicates the pixels to render at end of line in the low 3 bits (0xF8:
;      8px, 0xFF: 1px).
;
; Tile offset bases in 4bpp modes:
; 0x00 - 0x3F: 0x0000
; 0x40 - 0x7F: 0x0800
; 0x80 - 0xBF: 0xF000 (due to the muls)
; 0xC0 - 0xFF: 0xF800 (due to the muls)
;
; 6px wide attribute mode output:
; Color can be set for pixel 1. After 2 tile indices, 1 attribute byte
; follows, high nybble of first specifying fg. color for the first tile.
;
; Partial tile at the begin & end:
; 1 - 8 pixels may display on the end, and 0 - 7 on the begin. 8 pixels would
; mean no scrolling. This allows for having all tiles interleaved when no
; scrolling is present, so only one column of extra code is necessary, only
; for types actually supported for scrolling.
;
; The 6px wide 1bpp tile mode and the 2bpp region may wreck the output (if
; partially scrolled off on the right). This can not be worked around, and it
; is not really critical either (who uses these modes should use them
; properly).
;
; The Video Stack is empty at this point, so can be restored to its base.
;

; Local 4bpp Mode 74 scanline loop with exact mid-line 31.468 kHz DAC write (cmid @ cy 913).
; All Lolo screens use Row Mode 0 (4bpp ROM/RAM tiles, X-scroll=0).

cramt:
	; 4bpp RAM tiles (cloop)
	add   ZH,      r21     ; (13) RAM tiles adjusted base
	add   ZL,      r13     ; (14) Row select
	out   PIXOUT,  r4      ; (15) Pixel 2
	ld    YL,      Z+      ; (17)
	ld    XL,      Z+      ; (19)
	ld    r2,      Y       ; (21)
	out   PIXOUT,  r5      ; (22) Pixel 3
	ld    r4,      X       ; (24)
	swap  YL               ; (25)
	swap  XL               ; (26)
	ld    r3,      Y       ; (28)
	out   PIXOUT,  r6      ; (29) Pixel 4
	ld    r5,      X       ; (31)
	ld    YL,      Z+      ; (33)
	ld    XL,      Z+      ; (35)
	out   PIXOUT,  r7      ; (36) Pixel 5
	lpm   r0,      Z       ; (39) Dummy load (nop)
	rjmp  c4tail           ; (41)

cb80ff:
	; 0x80 - 0xFF 4bpp ROM & RAM tiles (cloop)
	out   PIXOUT,  r3      ; ( 8) Pixel 1
	movw  ZL,      r0      ; ( 9)
	sbrc  ZH,      3       ; (10 / 11)
	rjmp  cramt            ; (12)
	add   ZH,      r12     ; (12) ROM 4bpp, tiles 0x80 - 0xBF adjusted base
	rjmp  c4com            ; (14)

; 0x80..0xFF stub for cmid (6 words, within -42 words of cmid's brcs!)
cmid_80ff:
	out   PIXOUT,  r3      ; ( 8) Pixel 1
	movw  ZL,      r0      ; ( 9)
	sbrc  ZH,      3       ; (10 / 11)
	rjmp  cmid_ramt        ; (12)
	add   ZH,      r12     ; (12) ROM 4bpp 0x80..0xBF
	rjmp  cmid_4com        ; (14)

cloop:
	; Normal loop entry point
	out   PIXOUT,  r2      ; ( 1) Pixel 0
centry:
	; Scanline render entry point (at cycle 1)
	pop   ZL               ; ( 3)
	muls  ZL,      r25     ; ( 5) cccc sttt ttt0 0000
	brcs  cb80ff           ; ( 6 /  7)
	nop                    ; ( 7)
	out   PIXOUT,  r3      ; ( 8) Pixel 1
	nop                    ; ( 9)
	movw  ZL,      r0      ; (10)
	mov   r0,      r10     ; (11) ROM 4bpp, tiles 0x00 - 0x3F base
	sbrc  ZH,      3       ; (12 / 13)
	mov   r0,      r11     ; (13) ROM 4bpp, tiles 0x40 - 0x7F base
	add   ZH,      r0      ; (14)
c4com:
	; 4bpp ROM tiles
	out   PIXOUT,  r4      ; (15) Pixel 2
	add   ZL,      r13     ; (16) Row select
	lpm   YL,      Z+      ; (19)
	ld    r2,      Y       ; (21)
	out   PIXOUT,  r5      ; (22) Pixel 3
	swap  YL               ; (23)
	ld    r3,      Y       ; (25)
	lpm   XL,      Z+      ; (28)
	out   PIXOUT,  r6      ; (29) Pixel 4
	ld    r4,      X       ; (31)
	swap  XL               ; (32)
	lpm   YL,      Z+      ; (35)
	out   PIXOUT,  r7      ; (36) Pixel 5
	ld    r5,      X       ; (38)
	lpm   XL,      Z+      ; (41)
c4tail:
	subi  r18,     8       ; (42) Bill count of pixels output
	out   PIXOUT,  r8      ; (43) Pixel 6
	ld    r6,      Y       ; (45)
	ld    r8,      X       ; (47)
	swap  YL               ; (48)
	swap  XL               ; (49)
	out   PIXOUT,  r9      ; (50) Pixel 7
	ld    r7,      Y       ; (52)
	ld    r9,      X       ; (54)
	brcc  cloop            ; (55 / 56 = 0)
	nop                    ; (56 = 0) Fall through after 10 tiles into mid-line tile!

;
; Mid-line tile (Iteration 11, Row Mode 0 4bpp ROM/RAM):
; Outputs Tile 10 while loading Tile 11, reloads r18 = 96 (13 remaining tiles),
; and writes preloaded r14 (ApuMidSample) to OCR2A at exact cycle 913 (31.468 kHz)!
;
cmid:
	out   PIXOUT,  r2      ; ( 1) Pixel 0
	pop   ZL               ; ( 3)
	muls  ZL,      r25     ; ( 5)
	brcs  cmid_80ff        ; ( 6 /  7)
	movw  ZL,      r0      ; ( 7)
	out   PIXOUT,  r3      ; ( 8) Pixel 1
	mov   r0,      r10     ; ( 9) ROM 4bpp 0x00..0x3F
	sbrc  ZH,      3       ; (10 / 11)
	mov   r0,      r11     ; (11) ROM 4bpp 0x40..0x7F
	add   ZH,      r0      ; (12)
	nop                    ; (13)
	nop                    ; (14)
cmid_4com:
	out   PIXOUT,  r4      ; (15) Pixel 2
	add   ZL,      r13     ; (16)
	lpm   YL,      Z+      ; (19)
	ld    r2,      Y       ; (21)
	out   PIXOUT,  r5      ; (22) Pixel 3
	swap  YL               ; (23)
	ld    r3,      Y       ; (25)
	lpm   XL,      Z+      ; (28)
	out   PIXOUT,  r6      ; (29) Pixel 4
	ld    r4,      X       ; (31)
	swap  XL               ; (32)
	lpm   YL,      Z+      ; (35)
	out   PIXOUT,  r7      ; (36) Pixel 5
	ld    r5,      X       ; (38)
	lpm   XL,      Z+      ; (41)
cmid_tail:
	ldi   r18,     96      ; (42) Remaining 13 iterations in cloop2 (96..0 -> 0xF8)
	out   PIXOUT,  r8      ; (43) Pixel 6
	ld    r6,      Y       ; (45)
	ld    r8,      X       ; (47)
	swap  YL               ; (48)
	swap  XL               ; (49)
	out   PIXOUT,  r9      ; (50) Pixel 7
	ld    r7,      Y       ; (52)
	ld    r9,      X       ; (54)
	sts   _SFR_MEM_ADDR(OCR2A), r14 ; (56 = 0) Exact mid-line 31.468 kHz DAC write @ cy 913!
cloop2:
	; Second half (13 iterations: Tiles 12..23 + trailing tile -> cend0!)
	out   PIXOUT,  r2      ; ( 1) Pixel 0
	pop   ZL               ; ( 3)
	muls  ZL,      r25     ; ( 5)
	brcs  c2_80ff          ; ( 6 /  7)
	movw  ZL,      r0      ; ( 7)
	out   PIXOUT,  r3      ; ( 8) Pixel 1
	mov   r0,      r10     ; ( 9) ROM 4bpp 0x00..0x3F
	sbrc  ZH,      3       ; (10 / 11)
	mov   r0,      r11     ; (11) ROM 4bpp 0x40..0x7F
	add   ZH,      r0      ; (12)
	nop                    ; (13)
	nop                    ; (14)
c2_4com:
	out   PIXOUT,  r4      ; (15) Pixel 2
	add   ZL,      r13     ; (16)
	lpm   YL,      Z+      ; (19)
	ld    r2,      Y       ; (21)
	out   PIXOUT,  r5      ; (22) Pixel 3
	swap  YL               ; (23)
	ld    r3,      Y       ; (25)
	lpm   XL,      Z+      ; (28)
	out   PIXOUT,  r6      ; (29) Pixel 4
	ld    r4,      X       ; (31)
	swap  XL               ; (32)
	lpm   YL,      Z+      ; (35)
	out   PIXOUT,  r7      ; (36) Pixel 5
	ld    r5,      X       ; (38)
	lpm   XL,      Z+      ; (41)
c2_tail:
	subi  r18,     8       ; (42) Bill 8 pixels
	out   PIXOUT,  r8      ; (43) Pixel 6
	ld    r6,      Y       ; (45)
	ld    r8,      X       ; (47)
	swap  YL               ; (48)
	swap  XL               ; (49)
	out   PIXOUT,  r9      ; (50) Pixel 7
	ld    r7,      Y       ; (52)
	ld    r9,      X       ; (54)
	brcc  cloop2           ; (55 / 56 = 0)
cend0:
	; Compact 8-pixel trailing tile (exact 56 cycles -> cend @ 1697, zero X-scroll overhead)
	ldi   r24,     lo8(M74_VIDEO_STACK + 15) ; (56 = 0)
	out   PIXOUT,  r2      ; ( 1) Pixel 0
	ldi   r25,     hi8(M74_VIDEO_STACK + 15) ; ( 2)
	out   STACKL,  r24     ; ( 3) Restore the empty Video stack
	out   STACKH,  r25     ; ( 4)
	lpm   r0,      Z       ; ( 7)
	out   PIXOUT,  r3      ; ( 8) Pixel 1
	lpm   r0,      Z       ; (11)
	lpm   r0,      Z       ; (14)
	out   PIXOUT,  r4      ; (15) Pixel 2
	lpm   r0,      Z       ; (18)
	lpm   r0,      Z       ; (21)
	out   PIXOUT,  r5      ; (22) Pixel 3
	lpm   r0,      Z       ; (25)
	lpm   r0,      Z       ; (28)
	out   PIXOUT,  r6      ; (29) Pixel 4
	lpm   r0,      Z       ; (32)
	lpm   r0,      Z       ; (35)
	out   PIXOUT,  r7      ; (36) Pixel 5
	lpm   r0,      Z       ; (39)
	lpm   r0,      Z       ; (42)
	out   PIXOUT,  r8      ; (43) Pixel 6
	lpm   r0,      Z       ; (46)
	lpm   r0,      Z       ; (49)
	out   PIXOUT,  r9      ; (50) Pixel 7
	lpm   r0,      Z       ; (53)
	clr   r18              ; (54)
	rjmp  cend             ; (56 = 1697!)

; 0x80..0xFF handler for cloop2 (within +59 words of brcs!)
c2_80ff:
	out   PIXOUT,  r3      ; ( 8) Pixel 1
	movw  ZL,      r0      ; ( 9)
	sbrc  ZH,      3       ; (10 / 11)
	rjmp  c2_ramt          ; (12)
	add   ZH,      r12     ; (12) ROM 4bpp 0x80..0xBF
	rjmp  c2_4com          ; (14)
c2_ramt:
	add   ZH,      r21     ; (13) RAM 4bpp 0xC0..0xFF
	add   ZL,      r13     ; (14)
	out   PIXOUT,  r4      ; (15) Pixel 2
	ld    YL,      Z+      ; (17)
	ld    XL,      Z+      ; (19)
	ld    r2,      Y       ; (21)
	out   PIXOUT,  r5      ; (22) Pixel 3
	ld    r4,      X       ; (24)
	swap  YL               ; (25)
	swap  XL               ; (26)
	ld    r3,      Y       ; (28)
	out   PIXOUT,  r6      ; (29) Pixel 4
	ld    r5,      X       ; (31)
	ld    YL,      Z+      ; (33)
	ld    XL,      Z+      ; (35)
	out   PIXOUT,  r7      ; (36) Pixel 5
	lpm   r0,      Z       ; (39) Dummy load (nop)
	rjmp  c2_tail          ; (41)

cmid_ramt:
	add   ZH,      r21     ; (13) RAM 4bpp 0xC0..0xFF (cmid)
	add   ZL,      r13     ; (14)
	out   PIXOUT,  r4      ; (15) Pixel 2
	ld    YL,      Z+      ; (17)
	ld    XL,      Z+      ; (19)
	ld    r2,      Y       ; (21)
	out   PIXOUT,  r5      ; (22) Pixel 3
	ld    r4,      X       ; (24)
	swap  YL               ; (25)
	swap  XL               ; (26)
	ld    r3,      Y       ; (28)
	out   PIXOUT,  r6      ; (29) Pixel 4
	ld    r5,      X       ; (31)
	ld    YL,      Z+      ; (33)
	ld    XL,      Z+      ; (35)
	out   PIXOUT,  r7      ; (36) Pixel 5
	lpm   r0,      Z       ; (39) Dummy load (nop)
	rjmp  cmid_tail        ; (41)



;
; Horizontal size reduction block (this part is normally jumped over)
;
drloop:
#if (M74_SD_ENABLE != 0)
	M74WT_R24      15      ; (16)
	movw  ZL,      r14     ; (17) ZH:ZL, r15:r14 Target pointer
	rcall m74_spiload_core ; (52) 35 cycles
	movw  r14,     ZL      ; (53) r15:r14, ZH:ZL Target pointer
#else
	M74WT_R24      52      ; (53)
#endif
	subi  r22,     8       ; (54)
	brcs  drend            ; (55 / 56 = 0)
	rjmp  drloop           ; ( 1)
;
; Return for exiting the scanline loop (this part is normally jumped over)
;
sclpret:
	rjmp  m74_scloopr      ; (1707)



cend:
	;
	; At this point 25 tiles worth of cycles were consumed, the cycle
	; counter should be at:
	;  227 (HSync)
	;   20 (Preparation code)
	;   51 (Prolog)
	;   -1 (Cycles after entry before Pixel 0)
	; 1400 (25 tiles including the trailing part)
	; ----
	; 1697
	;
m74_scloop_sr:
	out   PIXOUT,  r18     ; (1698) Right border (blanking) starts (r18 zero)



;
; Horizontal size reduction, trailing part. In r22 the horizontal size is
; preserved from before the scanline.
;
	subi  r22,     8       ; ( 1)
	brcc  drloop           ; ( 2 /  3) (1700)
drend:



;
; Loop test condition: If the scanline counter reached the count of lines to
; render, return. It is possible to request zero lines. Note: NO CALL! It
; resets the Video Stack to its base!
;
; Entry is at cycle 1700. (the rjmp must be issued at 1698)
; Exit is at 1707.
;
m74_scloop:
	lds   r22,     render_lines_count ; (1702)
	cp    r22,     r16     ; (1703)
	breq  sclpret          ; (1704 / 1705)
	clr   YL               ; (1705) YL is used as a zero register until Color0 reload



;
; Row management code
;
; r23: Zero
; r16: Scanline counter (Normally 0 => 223)
; r17: Logical row counter
;
; Cycles:
;  18 (Row select)
;  36 (Tile descriptor load)
;  16 (Tile index load)
; ---
;  70
;
	lds   r9,      m74_config   ; ( 2)
	lds   ZL,      v_rows_lo    ; ( 4)
	lds   ZH,      v_rows_hi    ; ( 6)
	ld    r25,     Z+      ; ( 8)
	cp    r25,     r16     ; ( 9)
	brne  mrespl           ; (10 / 11) Did not reach new split point yet
	ld    r17,     Z+      ; (12) Load new logical row counter
	ld    r20,     Z+      ; (14) Load new X shift
	sts   v_rows_lo, ZL    ; (16)
	sts   v_rows_hi, ZH    ; (18)
mrese:
	;
	; Load tile descriptors
	;
	lds   ZL,      m74_tdesc_lo ; ( 2)
	lds   ZH,      m74_tdesc_hi ; ( 4)
	mov   r24,     r17     ; ( 5)
	lsr   r24              ; ( 6)
	lsr   r24              ; ( 7)
	lsr   r24              ; ( 8) Tile descriptor offset from log. row counter
	add   ZL,      r24     ; ( 9)
	adc   ZH,      YL      ; (10)
	sbrs  r9,      1       ; (11 / 12)
	rjmp  mrtiro           ; (13)
	ld    ZL,      Z       ; (14) Tile descriptor index from RAM
	rjmp  mrtira           ; (16)
mrespl:
	; Row select - no reload path
	sbiw  ZL,      2       ; (13) No new line: just load prev. X shift
	ld    r20,     Z       ; (15)
	nop                    ; (16)
	rjmp  mrese            ; (18)
mrtdra:
	subi  ZL,      lo8(-(M74_RAMTD_OFF - 128)) ; (21)
	sbci  ZH,      hi8(-(M74_RAMTD_OFF - 128)) ; (22)
	rjmp  .                ; (24)
	ld    r22,     Z+      ; (26)
	ld    r10,     Z+      ; (28)
	ld    r11,     Z+      ; (30)
	ld    r12,     Z+      ; (32)
	ld    r21,     Z+      ; (34)
	rjmp  mrtdco           ; (36)
mrtiro:
	lpm   ZL,      Z       ; (16) Tile descriptor index from ROM
mrtira:
	clr   ZH               ; (17)
	sbrc  ZL,      7       ; (18 / 19) Bit 7 zero: ROM
	rjmp  mrtdra           ; (20)
	subi  ZL,      lo8(-(M74_ROMTD_OFF)) ; (20)
	sbci  ZH,      hi8(-(M74_ROMTD_OFF)) ; (21)
	lpm   r22,     Z+      ; (24)
	lpm   r10,     Z+      ; (27)
	lpm   r11,     Z+      ; (30)
	lpm   r12,     Z+      ; (33)
	lpm   r21,     Z+      ; (36)
mrtdco:
	;
	; Load tile indices
	;
	lds   ZL,      m74_tidx_lo  ; ( 2)
	lds   ZH,      m74_tidx_hi  ; ( 4)
	lsl   r24              ; ( 5)
	add   ZL,      r24     ; ( 6)
	adc   ZH,      YL      ; ( 7)
	sbrs  r9,      2       ; ( 8 /  9)
	rjmp  mtdroi           ; (10)
	; RAM tile index list
	ld    XL,      Z+      ; (11)
	ld    XH,      Z+      ; (13)
	nop                    ; (14)
	rjmp  mtdrie           ; (16)
mtdroi:
	; ROM tile index list
	lpm   XL,      Z+      ; (13)
	lpm   XH,      Z+      ; (16)
mtdrie:



;
; Process Color 0 reloading if enabled, otherwise an SD load slot. YL is zero
; at this point.
;
; 40 cycles
;
; At 1815 at the end
;
#if (M74_COL0_OFF != 0)
	sbrs  r9,      4       ; ( 1 /  2)
	rjmp  c0rl0            ; ( 3) Reload disabled
	mov   ZL,      r17     ; ( 3) Create Color0 table from logical scanline ctr.
	ldi   ZH,      hi8(M74_COL0_OFF) ; ( 4)
	ld    r8,      Z       ; ( 6) Color0 table
	st    Y+,      r8      ; ( 8)
	st    Y+,      r8      ; (10)
	st    Y+,      r8      ; (12)
	st    Y+,      r8      ; (14)
	st    Y+,      r8      ; (16)
	st    Y+,      r8      ; (18)
	st    Y+,      r8      ; (20)
	st    Y+,      r8      ; (22)
	st    Y+,      r8      ; (24)
	st    Y+,      r8      ; (26)
	st    Y+,      r8      ; (28)
	st    Y+,      r8      ; (30)
	st    Y+,      r8      ; (32)
	st    Y+,      r8      ; (34)
	st    Y+,      r8      ; (36)
	st    Y+,      r8      ; (38)
	rjmp  c0rle            ; (40)
c0rl0:
#if (M74_SD_ENABLE != 0)
	movw  ZL,      r14     ; ( 4) ZH:ZL, r15:r14 Target pointer
	rcall m74_spiload_core ; (39) 35 cycles
	movw  r14,     ZL      ; (40) r15:r14, ZH:ZL Target pointer
#else
	M74WT_R24      37      ; (40)
#endif
c0rle:
#else
#if (M74_SD_ENABLE != 0)
	M74WT_R24      3       ; ( 3)
	movw  ZL,      r14     ; ( 4) ZH:ZL, r15:r14 Target pointer
	rcall m74_spiload_core ; (39) 35 cycles
	movw  r14,     ZL      ; (40) r15:r14, ZH:ZL Target pointer
#else
	M74WT_R24      40      ; (40)
#endif
#endif



;
; The hsync_pulse part for the new scanline.
;
; Normally in "conventional" graphics modes this is an "rcall hsync_pulse"
; into the kernel, however here even those cycles were needed. I count the
; cycles of the line beginning with that rcall, so the hsync cbi ends on
; cycle 5.
;
; Note that the "sync_pulse" variable is not updated, which is normally a
; decrementing counter for managing the mode. It is not used within the
; display portion, so I only update it proper after the display ends (by
; subtracting r16, the amount of lines which skipped updating it).
;
; The "update_sound" function destroys r0, r1, Z and the T flag in SREG.
;
; HSYNC_USABLE_CYCLES:
; 215 (Allowing 4CH audio or either 5CH or the UART)
;
; From the prolog some calculations are moved here so to make it possible
; to shift the display a bit around for proper centering.
;
; Cycle counter is at 227 on its end
;
	sbiw  XL,      1       ; (1817) Adjust for stack (pre-incrementing)
	movw  r4,      XL      ; (1818) r5:r4, XH:XL, putting it aside
	mov   r19,     r22     ; (1819) Split the config byte
	mov   r23,     r22     ; (1820 = 0)
	andi  r19,     0x07    ; (   1) Mode selector's final resting place is r19
	andi  r22,     0x18    ; (   2) Row width
	andi  r23,     0xE0    ; (   3) High bits masked (used for 1bpp tile index)
	cbi   _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN ; (   5)
	ldi   r18,     192     ; (   6) No. of pixels to output
	andi  r20,     0x07    ; (   7) Mask X shift to 0 - 7
	ldi   ZL,      2       ; (   8)
	nop                    ; (   9)
	rcall update_sound     ; (  12) (+ LOLO_AUDIO_HSYNC_CYCLES = 254, immune to --relax!)
	; Lolo uses Row Mode 0 (24 tiles, X-scroll=0) on all screens: direct fall-through
	; reclaims 12 cycles from skipped dfred/mtm/pnscr branches (250 + 12 = 262 budget, 0 px shift!)
	M74WT_R24      262 - LOLO_AUDIO_HSYNC_CYCLES
dfend:
	mov   XH,      r17     ; ( 1)
	andi  XH,      0x07    ; ( 2)
	swap  YL               ; ( 3)
	lsl   XH               ; ( 4)
	lsl   XH               ; ( 5)
	mov   r13,     XH      ; ( 6)
	ldi   r25,     32      ; ( 7)
	mov   XH,      YH      ; ( 8)
	clr   r2               ; ( 9)
	inc   r16              ; (10)
	inc   r17              ; (11)
	lds   r14,     ApuMidSample ; (13) preload mid-line 31.468 kHz DAC sample into unused r14!
	ld    r24,     Y       ; (15)
	out   STACKL,  r4      ; (16)
	out   STACKH,  r5      ; (17)
	clr   r3               ; (18)
	movw  r4,      r2      ; (19)
	movw  r6,      r2      ; (20)
	movw  r8,      r2      ; (21)
	ldi   r18,     72      ; (22) 10 tiles in cloop -> 1 mid tile (OCR2A=r14 @ cy 913) -> 13 tiles in cloop2!
	rjmp  centry           ; (24) Go for the scanline output (EXACT same cycle as stock Mode 74!)

