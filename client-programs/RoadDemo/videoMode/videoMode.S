/*
 * RoadDemo span video mode
 * Line timing shell from Uzebox video mode 1 by Alec Bourque (GPL-3.0)
 *
 * Spec
 * ----
 * Type:          runs of one colour ("spans"), rebuilt by the program every frame
 * Cycles/pixel:  6, 240 pixels across
 * Rows:          88, each shown on 2 scanlines (176 lines)
 *
 * A run is written to the DAC once and held, so a row costs a few cycles per
 * run rather than per pixel. The out-to-out time of a run of n pixels is
 * exactly 6n clocks, so runs must be 2 pixels or more and each row's runs must
 * add up to exactly 240 pixels: render_span_line then always takes the same
 * 1460 clocks as mode 1's render_tile_line, which keeps hsync timing.
 *
 * Row format: count(>=1), then count pairs of (colour, n-1). span_rows[]
 * points at each row, so the program can replace rows one at a time while
 * the rest stay on screen: there is never a frame with nothing to show.
 * Rows 0..SPAN_ROW0-1 are not shown: span_rows[] starts at SPAN_ROW0.
 *
 * Above the rows is a text strip: STRIP_LINES lines of STRIP_COLS
 * characters from strip_text[], each an index into strip_font(flash, made
 * by tools/make_data.py): per character STRIP_LINES rows of 6 pixels in
 * their own colours, like mode 1's 6 pixel wide tiles. The lines between
 * the top of the screen and the strip are not drawn at all, which leaves
 * their time to the program.
 */

.global sub_video_mode_span
.global span_buf
.global span_rows
.global strip_text
.global span_line0
.global blank_line
.global InitializeVideoMode
.global DisplayLogo
.global VideoModeVsync
.global ClearVram
.global SetFont
.global vram

.section .bss
	span_buf:	.space SPAN_BUF_SIZE
	span_line0:	.space 1	;sync_pulse when the last frame started
	strip_text:	.space STRIP_COLS	;the strip's characters(strip_font indices)
	vram:		.space 1

.section .data
	blank_line:	.byte 1, 0x00, SCREEN_W-1
	span_tab:
	.rept SCREEN_ROWS-SPAN_ROW0
		.word blank_line
	.endr
	;row r is at span_rows[r], r >= SPAN_ROW0
	.set span_rows, span_tab - 2*SPAN_ROW0

.section .text

;*************************************************
; Called by the kernel at the first rendered line.
; Registers kept across lines:
;   X        current position in the row
;   Y        the next row's entry in span_rows
;   r8:r9    start of the current row (shown twice)
;   r10      scanlines left
;   r22      0 = first copy of a row, 1 = second copy
; and for the strip:
;   r11      strip lines left    r23  bytes per character(STRIP_LINES*6)
;   r24:r25  strip_font + this line's row * 6
;*************************************************
sub_video_mode_span:

	;align with the next hsync, as mode 1 does(1353 clocks to the first hsync)
	WAIT r19,1339

	lds  r16,sync_pulse		;2
	sts  span_line0,r16		;2
	ldi  YL,lo8(span_tab)		;1
	ldi  YH,hi8(span_tab)		;1
	ldi  r16,SPAN_LINES		;1
	mov  r10,r16			;1
	ldi  r16,STRIP_LINES		;1
	mov  r11,r16			;1
	clr  r22			;1
	ldi  r23,STRIP_LINES*6		;1
	ldi  r24,lo8(strip_font)	;1
	ldi  r25,hi8(strip_font)	;1  (14)

	;the text strip, with the same line timing as the rows below
next_strip_line:
	rcall hsync_pulse

	WAIT r19,HSYNC_USABLE_CYCLES - AUDIO_OUT_HSYNC_CYCLES + CENTER_ADJUSTMENT

	call render_strip_line

	WAIT r19,51 - CENTER_ADJUSTMENT

	dec  r11			;1
	breq strip_end			;1/2
	WAIT r19,16			;16
	rjmp next_strip_line		;2  (20 to the next hsync, as below)

strip_end:
	;the first row(2 so far)
	ld   XL,Y+			;2
	ld   XH,Y+			;2
	movw r8,XL			;1
	WAIT r19,10			;10
	rjmp next_span_line		;2  (20)

next_span_line:
	rcall hsync_pulse

	WAIT r19,HSYNC_USABLE_CYCLES - AUDIO_OUT_HSYNC_CYCLES + CENTER_ADJUSTMENT

	call render_span_line

	WAIT r19,51 - CENTER_ADJUSTMENT

	dec  r10			;1
	breq span_frame_end		;1/2

	;18 clocks to the next hsync on both paths, as mode 1
	inc  r22			;1
	andi r22,1			;1
	brne span_repeat		;1/2
	;second copy done: move on to the next row
	ld   XL,Y+			;2
	ld   XH,Y+			;2
	movw r8,XL			;1
	rjmp span_next			;2  (10)
span_repeat:
	;first copy done: show the same row again
	movw XL,r8			;1
	nop
	nop
	nop
	nop
	nop				;(10)
span_next:
	WAIT r19,6
	rjmp next_span_line		;2  (18)

span_frame_end:
	WAIT r19,17

	rcall hsync_pulse

	;set vsync flag & flip field
	lds  ZL,sync_flags
	ldi  r20,SYNC_FLAG_FIELD
	eor  ZL,r20
	ori  ZL,SYNC_FLAG_VSYNC
	sts  sync_flags,ZL

	;clear any pending timer int
	ldi  ZL,(1<<OCF1A)
	sts  _SFR_MEM_ADDR(TIFR1),ZL

	ret

;*************************************************
; Draws one row of runs from X, X left at the next row.
; 1460 clocks from the first instruction to the end of ret, the first pixel
; at clock 15: the same as mode 1's render_tile_line.
;*************************************************
render_span_line:
	ld   r18,X+			;2 run count
	WAIT r19,11			;11

span_run:
	ld   r16,X+			;2 colour
	out  VIDEO_PORT,r16 ;1 the run starts
	ld   r17,X+			;2 length-1(k >= 1)
	rjmp span_dec			;2
span_hold:
	lpm  r19,Z			;3 (delay)
span_dec:
	dec  r17			;1
	brne span_hold			;2/1  3 for the first, 6 a pixel after, 5 for the last: 6k-4
	dec  r18			;1
	brne span_run			;2/1  out to out, the out included: 1+2+2+6k-4+1+2+2 = 6(k+1)

	;the last run: 1+2+2+6k-4+1+1 so far, 3 more to fill its last pixel
	clr  r16			;1
	rjmp .				;2
	out  VIDEO_PORT,r16 ;1 black after the last pixel
	ret				;4

;*************************************************
; Draws one line of the strip: STRIP_COLS characters of 6 pixels, then
; moves r24:r25 on a row. The same 1460 clocks and first pixel at clock 15
; as render_span_line. Takes r23, r24:r25; uses r0, r1, r16, r18, r20, X, Z
;*************************************************
render_strip_line:
	ldi  XL,lo8(strip_text)		;1
	ldi  XH,hi8(strip_text)		;1
	ld   r20,X+			;2 the first character
	mul  r20,r23			;2
	add  r0,r24			;1
	adc  r1,r25			;1
	movw ZL,r0			;1
	ldi  r18,STRIP_COLS		;1
	rjmp .				;2  (12)

strip_char:
	lpm  r16,Z+			;3 pixel 0
	out  VIDEO_PORT,r16		;1
	ld   r20,X+			;2 the next character
	lpm  r16,Z+			;3 pixel 1
	out  VIDEO_PORT,r16		;1
	mul  r20,r23			;2 its glyph
	lpm  r16,Z+			;3 pixel 2
	out  VIDEO_PORT,r16		;1
	add  r0,r24			;1 this row of it
	adc  r1,r25			;1
	lpm  r16,Z+			;3 pixel 3
	out  VIDEO_PORT,r16		;1
	rjmp .				;2
	lpm  r16,Z+			;3 pixel 4
	out  VIDEO_PORT,r16		;1
	lpm  r16,Z+			;3 pixel 5
	movw ZL,r0			;1
	dec  r18			;1
	out  VIDEO_PORT,r16		;1
	brne strip_char			;2/1  6 clocks a pixel throughout

	;after the last pixel: 1 so far, 5 to fill it
	clr  r16			;1
	adiw r24,6			;2 the next row of every glyph
	nop				;1
	out  VIDEO_PORT,r16		;1 black after the last pixel
	ret				;4

;*************************************************
; Kernel callbacks this mode does not need
;*************************************************
InitializeVideoMode:
DisplayLogo:
VideoModeVsync:
ClearVram:
SetFont:
	ret
