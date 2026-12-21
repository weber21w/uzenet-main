/*
 *  Uzebox Kernel - Mode 0 Thin-Client (38x24 Full 6x8 RAM-Font Bootloader 6)
 *  Based on Bootloader Mode 0 by Sandor Zsuga (Jubatian), 2017.
 *  Licensed under GPL-3.0-or-later.
 *
 *  Spec (UZENET.UZE 1:1 Theme Match + RGB332 Mouse Cursor + 15.7kHz PCM Audio)
 *  ----
 *  Type:         Tile-based (row-interleaved 128-glyph 6x8 RAM font at 0x0100)
 *  Cycles/Pixel: 6
 *  Tile Width:   6 (full 6px glyph, zero forced gap = 36 cycles/tile)
 *  Tile Height:  8 (full 8 rows, zero forced gap)
 *  Resolution:   228x192 pixels (38x24 characters; 1:1 UZENET.UZE theme match)
 *  Icon:         16x16 RGB332 overlay (icon_buf[256], cols 0..3, 34 text cols)
 *  Cursor:       18x10 RGB332 ESP-composited sprite window (cur_buf[180], exact 6 cy/px)
 *  Colors:       Per-scanline 16-color FG/BG palette (pal_fg/pal_bg/linecol)
 *                plus 8-line selection highlight (ui_ctrl.hl_line / hl_color)
 */


.global ram_font
.global vram
.global pal_fg, pal_bg, linecol
.global icon_buf
.global ui_ctrl
.global cur_buf
.global audio_buf
.global res_sd_sector
.global ClearVram


#define PIXOUT VIDEO_PORT


/*
 * Fixed SRAM Layout (0x0100..0x0FFF; 233 B stack 0x1000..0x10E8; res_sd_struct @ 0x10E9):
 *   0x0100..0x04FF : ram_font[1024]    (128 glyphs x 8 rows, row-interleaved) ESP writable
 *   0x0500..0x088F : vram[912]         (38 x 24)                              ESP writable
 *   0x0890..0x094F : linecol[192]                                             ESP writable
 *   0x0950..0x095F : pal_fg[16]        (16 B aligned)                         ESP writable
 *   0x0960..0x096F : pal_bg[16]        (same page 0x09xx)                     ESP writable
 *   0x0970..0x097F : ui_ctrl[16]                                              ESP writable
 *                    +0: icon_y       (0..176, 200=hidden)
 *                    +1: cur_col_p1   (1..36 = cur_col + 1)
 *                    +2: hl_line      (0..184, 200=hidden)
 *                    +3: hl_color     ((fg << 4) | bg)
 *                    +4: video_flags  (bit 0: progress bar mode)
 *                    +5: prog_val     (0..255)
 *                    +6: audio_wr_pair (0..255, atomic 2-sample ring write idx)
 *                    +7: cur_y        (0..191, 200=hidden)
 *   0x0980..0x09FF : pad[128]
 *   0x0A00..0x0AFF : icon_buf[256]     (16x16 RGB332)                         ESP writable
 *   0x0B00..0x0BB3 : cur_buf[180]      (18x10 RGB332, single page 0x0Bxx)     ESP writable
 *   0x0BB4..0x0BFF : pad[76]
 *   0x0C00..0x0DFF : audio_buf[512]    (256 B align, 15.7kHz 8-bit PCM ring)  ESP writable
 *   0x0E00..0x0FFF : res_sd_sector[512] (256 B align, protected from ESP)
 */
.section .bss
.balign 256
ram_font:
	.space 1024             ; 0x0100..0x04FF (8 rows x 128 glyphs, 4 exact pages)
vram:
	.space VRAM_SIZE        ; 0x0500..0x088F (38 x 24 = 912 bytes)
linecol:
	.space 192              ; 0x0890..0x094F
pal_fg:
	.space 16               ; 0x0950..0x095F (16-byte aligned)
pal_bg:
	.space 16               ; 0x0960..0x096F (same page 0x09xx)
ui_ctrl:
	.space 16               ; 0x0970..0x097F
.balign 256
icon_buf:
	.space 256              ; 0x0A00..0x0AFF
.balign 256
cur_buf:
	.space 180              ; 0x0B00..0x0BB3 (18x10 RGB332 cursor window, page 0x0B)
.balign 256
audio_buf:
	.space 512              ; 0x0C00..0x0DFF
.balign 256
res_sd_sector:
	.space 512              ; 0x0E00..0x0FFF


.section .text

sub_video_mode0:

	; Align with next HSYNC (total to first rcall hsync_pulse = 1,353 cycles)
	; Setup = 24 cy, next_tile_line = 27 cy -> wait = 1,353 - 51 = 1,302 cy
	rcall joypad_delay              ; 775 cycles
	WAIT_ZL 527                     ; +527 = 1,302 cycles

	; Frame setup (constant 24 cycles using Z = ui_ctrl; ESP/reset guarantees 200=hidden)
	ldi   XL,      lo8(vram)        ; 1
	ldi   XH,      hi8(vram)        ; 1
	ldi   YL,      lo8(icon_buf)    ; 1
	ldi   YH,      hi8(icon_buf)    ; 1
	ldi   ZL,      lo8(linecol)     ; 1
	ldi   ZH,      hi8(linecol)     ; 1
	movw  r12,     ZL               ; 1
	ldi   ZL,      lo8(ui_ctrl)     ; 1
	ldi   ZH,      hi8(ui_ctrl)     ; 1
	ld    r11,     Z                ; 2 (icon_y: 0..176 or 200)
	ldd   r9,      Z + 1            ; 2 (cur_col_p1: 1..36)
	ldd   r14,     Z + 2            ; 2 (hl_line: 0..184 or 200)
	ldd   r15,     Z + 3            ; 2 (hl_color)
	ldd   r8,      Z + 7            ; 2 (cur_y: 0..191 or 200)
	ldi   r20,     lo8(cur_buf)     ; 1 (page-local cur_buf ptr in 0x0Bxx)
	ldi   r22,     37               ; 1
	sub   r22,     r9               ; 1 (right_tiles = 36 - cur_col = 37 - cur_col_p1)
	clr   r10                       ; 1 (y = 0..191)
	ldi   r23,     0                ; 1 (row = 0..7)


next_tile_line:
	; Per-scanline color lookup + 8-line highlight override (constant 27 cycles)
	movw  ZL,      r12              ; 1
	ld    r18,     Z+               ; 2
	movw  r12,     ZL               ; 1

	mov   r24,     r10              ; 1
	sub   r24,     r14              ; 1
	cpi   r24,     8                ; 1
	brsh  1f                        ; 1/2
	mov   r18,     r15              ; 1
1:
	mov   ZL,      r18              ; 1
	andi  ZL,      0x0F             ; 1
	ori   ZL,      lo8(pal_bg)      ; 1
	ldi   ZH,      hi8(pal_bg)      ; 1
	ld    r16,     Z                ; 2
	mov   r17,     r16              ; 1
	mov   ZL,      r18              ; 1
	swap  ZL                        ; 1
	andi  ZL,      0x0F             ; 1
	ori   ZL,      lo8(pal_fg)      ; 1
	ld    r18,     Z                ; 2

	ldi   r19,     SCREEN_TILES_H + 1 ; 1 (39 tiles: 1 dummy + 38 visible)
	clr   r2                        ; 1
	clr   r3                        ; 1
	movw  r4,      r2               ; 1
	movw  r6,      r2               ; 1

	; Next HSYNC pulse (154 cycles total; returns at T = 154; clobbers Z, r0, r1=0)
	rcall hsync_pulse

	; Row-interleaved 8-row RAM font at 0x0100..0x04FF (constant 6 cycles):
	; ZH = 0x01 + (r23 >> 1); r21 = (r23 & 1) ? 0x80 : 0x00
	mov   ZH,      r23              ; T = 155
	lsr   ZH                        ; T = 156
	ldi   r21,     0                ; T = 157
	brcc  1f                        ; T = 158/159
	ldi   r21,     0x80             ; T = 159
1:
	subi  ZH,      hi8(-(ram_font)) ; T = 160

	; Cursor vertical hit check: y in [cur_y, cur_y + 9] (constant 17 cycles -> T = 177)
	mov   r24,     ZH               ; T = 161 (save ram_font ZH across cur_strip)
	clt                             ; T = 162
	mov   r25,     r10              ; T = 163
	sub   r25,     r8               ; T = 164 (y - cur_y)
	cpi   r25,     10               ; T = 165 (10 cursor rows)
	brsh  no_cur_line               ; Taken: T = 167 | Not taken: T = 166
	mov   ZL,      r20              ; T = 167
	ldi   ZH,      hi8(cur_buf)     ; T = 168
	ld    r25,     Z+               ; T = 170 (px 0 preloaded!)
	mov   r20,     ZL               ; T = 171 (r20 = cur_ptr + 1)
	mov   ZH,      r24              ; T = 172 (restore ram_font ZH)
	mov   r19,     r9               ; T = 173 (left tiles = cur_col + 1)
	set                             ; T = 174 (T = 1 triggers cur_strip)
	nop                             ; T = 175
	rjmp  cur_chk_done              ; T = 177
no_cur_line:
	WAIT_ZL 10                      ; T = 177 (exact 10 cy = 4 B)
cur_chk_done:

	; Check if current scanline y is within [icon_y, icon_y + 15] (uses ZL; preserves r24/r25)
	mov   ZL,      r10              ; T = 178
	sub   ZL,      r11              ; T = 179
	cpi   ZL,      16               ; T = 180
	brsh  thin_text_line            ; Taken: T = 182; Not taken: T = 181

	; --- Icon scanline (16x16 RGB332 in cols 0..3, 34 text cols in 4..37) ---
	WAIT_ZL 144                     ; T = 325
	movw  r2,      r16              ; T = 326 (dummy tile outputs BG)
	movw  r4,      r16              ; T = 327
	movw  r6,      r16              ; T = 328
	adiw  XL,      4                ; T = 330 (skip cols 0..3)
	ldi   ZL,      16               ; T = 331
icon_pixels:
	ld    r0,      Y+               ; 2 cy
	out   PIXOUT,  r0               ; 1 cy (first pixel at T = 334, 6 cy/px)
	dec   ZL                        ; 1 cy
	brne  icon_pixels               ; exits at T = 426
	lpm   ZL,      Z                ; T = 429 (3 cy pad)
	out   PIXOUT,  r16              ; T = 430 (BG gap starts exact 6 cy after px 15)

	; Adjust cursor for icon scanline (cols 0..3 belong to icon_buf; constant 7 cy -> T = 437)
	brtc  1f                        ; T=0: 432 | T=1: 431
	subi  r19,     5                ; T=1: 432 (r19 was cur_col+1 -> C=0 iff cur_col >= 4)
	brcs  2f                        ; T=1,col<4: 434 | T=1,col>=4: 433
	inc   r19                       ; T=1,col>=4: 434 (r19 = cur_col - 3 >= 1)
	nop                             ; T=1,col>=4: 435
	rjmp  3f                        ; T=1,col>=4: 437
1:
	rjmp  .                         ; T=0: 434
	rjmp  4f                        ; T=0: 436
2:
	subi  r20,     -17              ; T=1,col<4: 435 (advance cur_ptr past skipped row)
	clt                             ; T=1,col<4: 436 (ESP composites cursor onto icon_buf)
4:
	ldi   r19,     SCREEN_TILES_H - 3 ; T=0 or col<4: 437 (35 tiles: 1 dummy + 34 text)
3:
	nop                             ; T = 438
	rjmp  sc_loop                   ; T = 440 (440 + 35*36 = exact T = 1700!)

thin_text_line:
	WAIT_ZL 114                     ; T = 296 (dummy tile 36 cy -> first text px at T = 332)

	; Full 6x8 seamless RAM-font scanline loop (36 cy/tile = exact 6 cy/px, zero forced gaps!)
sc_loop:
	out   PIXOUT,  r2               ;  0  (px 0)
	ld    ZL,      X+               ;  1..2
	or    ZL,      r21              ;  3
	dec   r19                       ;  4  (sets Z; preserved until brne)
	nop                             ;  5
	out   PIXOUT,  r3               ;  6  (px 1)
	ld    r0,      Z                ;  7..8 (RAM font fetch: 2 cy!)
	movw  r2,      r16              ;  9  (r2, r3 already output)
	sbrc  r0,      7                ; 10..11
	mov   r2,      r18
	out   PIXOUT,  r4               ; 12  (px 2)
	sbrc  r0,      6                ; 13..14
	mov   r3,      r18
	mov   r4,      r16              ; 15  (r4 already output)
	sbrc  r0,      5                ; 16..17
	mov   r4,      r18
	out   PIXOUT,  r5               ; 18  (px 3)
	mov   r5,      r16              ; 19  (r5 already output)
	sbrc  r0,      4                ; 20..21
	mov   r5,      r18
	rjmp  .                         ; 22..23
	out   PIXOUT,  r6               ; 24  (px 4)
	mov   r6,      r16              ; 25  (r6 already output)
	sbrc  r0,      3                ; 26..27
	mov   r6,      r18
	rjmp  .                         ; 28..29
	out   PIXOUT,  r7               ; 30  (px 5)
	mov   r7,      r16              ; 31  (r7 already output)
	sbrc  r0,      2                ; 32..33 (full 6th pixel!)
	mov   r7,      r18
	brne  sc_loop                   ; 34..35 (taken: 2 cy; falls through at cy 35!)
	brtc  sc_done                   ; 35: T=0 -> sc_done at T=1701; T=1 -> cur_strip at cy 0!

	; --- 18px full-RGB332 ESP-composited cursor strip (exact 72 cy = 2 tiles + r2..r7 = 3rd tile) ---
cur_strip:
	out   PIXOUT,  r25              ;  0  (px 0)
	mov   ZL,      r20              ;  1
	ldi   ZH,      hi8(cur_buf)     ;  2
	ldi   r19,     3                ;  3  (px 1..3 loop: 3 x 6 = 18 cy)
	ld    r25,     Z+               ;  4..5 (px 1)
1:
	out   PIXOUT,  r25              ;  6, 12, 18 (px 1, 2, 3)
	ld    r25,     Z+               ;  7..8, 13..14, 19..20 (px 2, 3, 4)
	dec   r19                       ;  9, 15, 21
	brne  1b                        ; 10..11, 16..17, 22 (not taken -> 23)
	clt                             ; 23  (right sc_loop will exit to sc_done)

	out   PIXOUT,  r25              ; 24  (px 4)
	adiw  XL,      2                ; 25..26 (advance X to vram[cur_col + 3])
	or    r19,     r22              ; 27  (r19 was 0 -> r19 = 36 - cur_col, 1..36)
	ld    r25,     Z+               ; 28..29 (px 5)

	out   PIXOUT,  r25              ; 30  (px 5)
	ld    r7,      Z+               ; 31..32 (px 17 -> r7! All 18 px arbitrary RGB332!)
	nop                             ; 33
	ld    r25,     Z+               ; 34..35 (px 6)

	out   PIXOUT,  r25              ; 36  (px 6)
	ld    r2,      Z+               ; 37..38 (px 12 -> r2)
	nop                             ; 39
	ld    r25,     Z+               ; 40..41 (px 7)

	out   PIXOUT,  r25              ; 42  (px 7)
	ld    r3,      Z+               ; 43..44 (px 13 -> r3)
	nop                             ; 45
	ld    r25,     Z+               ; 46..47 (px 8)

	out   PIXOUT,  r25              ; 48  (px 8)
	ld    r4,      Z+               ; 49..50 (px 14 -> r4)
	nop                             ; 51
	ld    r25,     Z+               ; 52..53 (px 9)

	out   PIXOUT,  r25              ; 54  (px 9)
	ld    r5,      Z+               ; 55..56 (px 15 -> r5)
	nop                             ; 57
	ld    r25,     Z+               ; 58..59 (px 10)

	out   PIXOUT,  r25              ; 60  (px 10)
	ld    r6,      Z+               ; 61..62 (px 16 -> r6)
	nop                             ; 63
	ld    r25,     Z+               ; 64..65 (px 11)

	out   PIXOUT,  r25              ; 66  (px 11)
	mov   ZH,      r24              ; 67  (restore ram_font ZH)
	mov   r20,     ZL               ; 68  (advance cur_ptr to next cursor row)
	nop                             ; 69
	rjmp  sc_loop                   ; 70..71 (resumes sc_loop at exact cy 72: r2..r7 = px 12..17!)

sc_done:
	out   PIXOUT,  r1               ; T = 1702 (r1 == 0 guaranteed by update_sound)
	sbiw  XL,      SCREEN_TILES_H + 1 ; T = 1704 (rewind 39 bytes on all paths)

scanline_done:
	WAIT_ZL 75                      ; T = 1779 (exact 1820cy HSYNC period)
	inc   r10                       ; T = 1779
	mov   r24,     r10              ; T = 1780
	cpi   r24,     FRAME_LINES      ; T = 1781
	breq  frame_end                 ; Taken: T = 1783; Not taken: T = 1782
	inc   r23                       ; T = 1783
	cpi   r23,     TILE_HEIGHT      ; T = 1784
	brne  no_next_row               ; Taken: T = 1786; Not taken: T = 1785
	clr   r23                       ; T = 1786
	adiw  XL,      SCREEN_TILES_H   ; T = 1788
	rjmp  1f                        ; T = 1790
no_next_row:
	rjmp  .                         ; T = 1788
	rjmp  .                         ; T = 1790
1:
	rjmp  next_tile_line            ; T = 1792 (+27 in next_tile_line = 1819 -> adjust WAIT_ZL 75!)

frame_end:
	WAIT_ZL 36                      ; T = 1820
	rcall hsync_pulse
	sbi   _SFR_IO_ADDR(GPIOR0), 6   ; Signal VSYNC to foreground
	sbi   _SFR_IO_ADDR(TIFR1), OCF1A
	ret


.section .text.ClearVram
ClearVram:
	ldi   r24,     lo8(VRAM_SIZE)
	ldi   r25,     hi8(VRAM_SIZE)
	ldi   XL,      lo8(vram)
	ldi   XH,      hi8(vram)
	rjmp  ClearRAM
