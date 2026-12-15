/*
 * videoMode22.s
 *
 * Video Mode 22: Horizontal 1bpp Arduboy-style API
 *
 * 128x64, 1bpp, horizontal byte layout
 * 16 bytes per row, 1024 bytes total
 *
 * Double buffer model:
 *	sBuffer[1024]		(C draw buffer)
 *	front_buffer[1024]	(displayed buffer)
 *
 * Layout:
 *	byte index = (y * 16) + (x >> 3)
 *	bit mask   = 0x80 >> (x & 7)
 *
 * Color semantics (Arduboy2-style):
 *	0 = BLACK  (clear)
 *	1 = WHITE  (set)
 *	2 = INVERT (toggle)
 *
 * Text:
 *	- ArduboySetTextColor(u8) and ArduboySetTextBackground(u8) supported.
 *	- If textColor == textBackground, background is treated as transparent.
 *	- ArduboyClear() resets cursor to (0,0).
 *	- ArduboyWrite(u8 ch) supported (like Print::write).
 *
 * Assets:
 *	- Put font + any other PROGMEM gfx blobs in gfx.inc.
 *	  This file must define: font6x8_h:
 */

.global InitializeVideoMode
.global DisplayLogo
.global VideoModeVsync
.global sub_video_mode_22

.global sBuffer

.global Display
.global ArduboyDisplay

.global ClearVram
.global ArduboyClear

.global ClearDisplayBuffer
.global SetPalette
.global SetInvert

.global ArduboySetCursor
.global ArduboyGetCursorX
.global ArduboyGetCursorY

.global ArduboySetTextColor
.global ArduboySetTextBackground
.global ArduboyWrite

.global DrawPixel
.global ArduboyDrawPixel
.global DrawFastHLine
.global ArduboyDrawFastHLine
.global DrawFastVLine
.global ArduboyDrawFastVLine
.global DrawBitmap
.global ArduboyDrawBitmap
.global DrawOverwriteRaw
.global SpritesDrawOverwrite
.global SpritesDrawPlusMask

.global ArduboyFillRect
.global ArduboyDrawRect
.global ArduboyDrawLine
.global ArduboyDrawCircle
.global ArduboyFillCircle

.global ArduboyPrint
.global ArduboyPrintU8
.global ArduboyPrintU16

.global __do_copy_data
.global __do_clear_bss

#ifndef VM22_STRIDE
	#define VM22_STRIDE 16
#endif

#ifndef VM22_ROWS
	#define VM22_ROWS 64
#endif

#ifndef VM22_LINE_REPEAT
	#define VM22_LINE_REPEAT 2
#endif

#if VM22_LINE_REPEAT == 2
	#define VM22_VISIBLE_LINES 128
#elif VM22_LINE_REPEAT == 3
	#define VM22_VISIBLE_LINES 192
#else
	#error "VM22_LINE_REPEAT must be 2 or 3"
#endif

.section .bss
sBuffer:
	.space 1024

front_buffer:
	.space 1024

/* one-byte lookahead pad for scanout from front_buffer */
vm22_front_pad:
	.space 1

arduboy_cursor_x:
	.space 2
arduboy_cursor_y:
	.space 2

.section .data
fg_color:		.byte 0xff
bg_color:		.byte 0x00
invert_flag:	.byte 0x00

text_color:		.byte 0x01		; default WHITE
text_bg:		.byte 0x00		; default BLACK

.section .text

; ---------------------------------------------------------
; Main video loop (Mode 12-style shell)
; Y = current row pointer in front_buffer
; Each logical row repeated VM22_LINE_REPEAT times
; Total scanlines emitted = VM22_VISIBLE_LINES
; ---------------------------------------------------------
sub_video_mode_22:
	clr r1
	ldi YL,lo8(front_buffer)
	ldi YH,hi8(front_buffer)

	WAIT r16, 1345   ;1350 - 15 - 0

	clr r20				; rendered scanlines counter

	ldi r21,VM22_LINE_REPEAT	; current repeat countdown
	mov r22,r21			; reload value

	ldi r23,VM22_VISIBLE_LINES	; total scanlines to emit
	ldi r24,VM22_STRIDE		; bytes per row (16)

vm22_next_scan_line:
	rcall hsync_pulse

	WAIT r19,282 - AUDIO_OUT_HSYNC_CYCLES + CENTER_ADJUSTMENT - 3 + 3

	rcall render_row

	WAIT r19,68 - CENTER_ADJUSTMENT + 0

	; repeat each row VM22_LINE_REPEAT times
	clt
	cpi r21,1
	breq .+2
	set
	brts .+2
	add YL,r24
	brts .+2
	adc YH,r1

	dec r21
	brne .+2
	mov r21,r22

	inc r20
	cp r20,r23
	brne vm22_next_scan_line

	nop
	rcall hsync_pulse

	; set vsync flag & flip field
	lds ZL,sync_flags
	ldi r20,SYNC_FLAG_FIELD
	ori ZL,SYNC_FLAG_VSYNC
	eor ZL,r20
	sts sync_flags,ZL

	; clear any pending timer int
	ldi ZL,(1<<OCF1A)
	sts _SFR_MEM_ADDR(TIFR1),ZL

	clr r1
	ret


; ---------------------------------------------------------
; render_row
; Mode 12 128-wide cadence, but reads horizontal row-major bytes.
;
; Input:
;	Y = row base in front_buffer (must not be modified)
; ---------------------------------------------------------
render_row:
	movw r2,YL				; save row base
	ldi r18,VM22_STRIDE		; 16 bytes

	lds r14,fg_color
	lds r15,bg_color

	; 6-cycle filler so setup matches Mode 12 submode1 timing
	lpm
	lpm

	ld r16,Y+				; preload first byte

vm22_main_loop_128:
	; pixel 0
	mov r0,r14
	sbrs r16,7
	mov r0,r15
	out _SFR_IO_ADDR(DATA_PORT),r0
	lpm
	lpm
	nop

	; pixel 1
	mov r0,r14
	sbrs r16,6
	mov r0,r15
	out _SFR_IO_ADDR(DATA_PORT),r0
	lpm
	lpm
	nop

	; pixel 2
	mov r0,r14
	sbrs r16,5
	mov r0,r15
	out _SFR_IO_ADDR(DATA_PORT),r0
	lpm
	lpm
	nop

	; pixel 3
	mov r0,r14
	sbrs r16,4
	mov r0,r15
	out _SFR_IO_ADDR(DATA_PORT),r0
	lpm
	lpm
	nop

	; pixel 4
	mov r0,r14
	sbrs r16,3
	mov r0,r15
	out _SFR_IO_ADDR(DATA_PORT),r0
	lpm
	lpm
	nop

	; pixel 5
	mov r0,r14
	sbrs r16,2
	mov r0,r15
	out _SFR_IO_ADDR(DATA_PORT),r0
	lpm
	lpm
	nop

	; pixel 6
	mov r0,r14
	sbrs r16,1
	mov r0,r15
	out _SFR_IO_ADDR(DATA_PORT),r0
	lpm
	lpm
	nop

	; pixel 7
	mov r0,r14
	sbrs r16,0
	mov r0,r15
	out _SFR_IO_ADDR(DATA_PORT),r0
	rjmp .					; 2-cycle filler (Mode 12 idiom)

	ld r16,Y+				; preload next byte
	dec r18
	brne vm22_main_loop_128

	; IMPORTANT: must be lpm, not nop
	lpm

	clr r0
	out _SFR_IO_ADDR(DATA_PORT),r0

	movw YL,r2				; restore row base
	ret


; ---------------------------------------------------------
; Display() / ArduboyDisplay()
; Copy draw buffer -> internal front buffer
; ---------------------------------------------------------
.section .text.Display
Display:
ArduboyDisplay:
	ldi XL,lo8(sBuffer)
	ldi XH,hi8(sBuffer)
	ldi ZL,lo8(front_buffer)
	ldi ZH,hi8(front_buffer)

	ldi r24,128				; 128 * 8 = 1024

vm22_display_copy_loop:
	ld r16,X+
	st Z+,r16
	ld r16,X+
	st Z+,r16
	ld r16,X+
	st Z+,r16
	ld r16,X+
	st Z+,r16
	ld r16,X+
	st Z+,r16
	ld r16,X+
	st Z+,r16
	ld r16,X+
	st Z+,r16
	ld r16,X+
	st Z+,r16

	dec r24
	brne vm22_display_copy_loop
	ret


; ---------------------------------------------------------
; ClearVram() / ArduboyClear()
; Clear draw buffer sBuffer + reset cursor to (0,0)
; ---------------------------------------------------------
.section .text.ClearVram
ClearVram:
ArduboyClear:
	clr r1
	ldi ZL,lo8(sBuffer)
	ldi ZH,hi8(sBuffer)

	ldi r24,128

vm22_clear_vram_loop:
	st Z+,r1
	st Z+,r1
	st Z+,r1
	st Z+,r1
	st Z+,r1
	st Z+,r1
	st Z+,r1
	st Z+,r1
	dec r24
	brne vm22_clear_vram_loop

	; cursor = 0,0
	sts arduboy_cursor_x,   r1
	sts arduboy_cursor_x+1, r1
	sts arduboy_cursor_y,   r1
	sts arduboy_cursor_y+1, r1
	ret


; ---------------------------------------------------------
; ClearDisplayBuffer()
; Clear internal front buffer only
; ---------------------------------------------------------
.section .text.ClearDisplayBuffer
ClearDisplayBuffer:
	clr r1
	ldi ZL,lo8(front_buffer)
	ldi ZH,hi8(front_buffer)

	ldi r24,128

vm22_clear_front_loop:
	st Z+,r1
	st Z+,r1
	st Z+,r1
	st Z+,r1
	st Z+,r1
	st Z+,r1
	st Z+,r1
	st Z+,r1
	dec r24
	brne vm22_clear_front_loop
	ret


; ---------------------------------------------------------
; SetPalette(fg, bg)
; r24=fg, r22=bg
; ---------------------------------------------------------
.section .text.SetPalette
SetPalette:
	sts fg_color,r24
	sts bg_color,r22
	ret


; ---------------------------------------------------------
; SetInvert(enabled)
; r24=0 off, nonzero on
; ---------------------------------------------------------
.section .text.SetInvert
SetInvert:
	sts invert_flag,r24
	ret


; ---------------------------------------------------------
; ArduboySetCursor(x,y)
; s16 x=r25:r24, s16 y=r23:r22
; ---------------------------------------------------------
.section .text.ArduboySetCursor
ArduboySetCursor:
	sts arduboy_cursor_x,   r24
	sts arduboy_cursor_x+1, r25
	sts arduboy_cursor_y,   r22
	sts arduboy_cursor_y+1, r23
	ret


; ---------------------------------------------------------
; ArduboyGetCursorX() -> s16 in r25:r24
; ---------------------------------------------------------
.section .text.ArduboyGetCursorX
ArduboyGetCursorX:
	lds r24,arduboy_cursor_x
	lds r25,arduboy_cursor_x+1
	ret


; ---------------------------------------------------------
; ArduboyGetCursorY() -> s16 in r25:r24
; ---------------------------------------------------------
.section .text.ArduboyGetCursorY
ArduboyGetCursorY:
	lds r24,arduboy_cursor_y
	lds r25,arduboy_cursor_y+1
	ret


; ---------------------------------------------------------
; ArduboySetTextColor(color)
; r24=color (0/1/2)
; ---------------------------------------------------------
.section .text.ArduboySetTextColor
ArduboySetTextColor:
	sts text_color,r24
	ret


; ---------------------------------------------------------
; ArduboySetTextBackground(color)
; r24=color (0/1/2)
; ---------------------------------------------------------
.section .text.ArduboySetTextBackground
ArduboySetTextBackground:
	sts text_bg,r24
	ret


; ---------------------------------------------------------
; ArduboyWrite(ch)
; r24=ch
; returns 1 in r24 (like Print::write)
; ---------------------------------------------------------
.section .text.ArduboyWrite
ArduboyWrite:
	mov r20,r24
	call ArduboyPrintChar5x7
	ldi r24,1
	ret


; ---------------------------------------------------------
; DrawPixel(x,y,color) / ArduboyDrawPixel
; x=r25:r24, y=r23:r22, color=r20 (0/1/2)
; ---------------------------------------------------------
.section .text.DrawPixel
DrawPixel:
ArduboyDrawPixel:
	clr r1

	; reject negative/out-of-range
	tst r25
	brne vm22_drawpixel_ret
	tst r23
	brne vm22_drawpixel_ret
	cpi r24,128
	brsh vm22_drawpixel_ret
	cpi r22,64
	brsh vm22_drawpixel_ret

	; X = &sBuffer[ y*16 + (x>>3) ]
	ldi XL,lo8(sBuffer)
	ldi XH,hi8(sBuffer)

	; add y*16: low=(y<<4), high=(y>>4)
	mov r18,r22
	mov r19,r22
	lsr r19
	lsr r19
	lsr r19
	lsr r19
	lsl r18
	lsl r18
	lsl r18
	lsl r18
	add XL,r18
	adc XH,r19

	; add x>>3
	mov r18,r24
	lsr r18
	lsr r18
	lsr r18
	add XL,r18
	adc XH,r1

	; mask = 0x80 >> (x&7)
	mov r18,r24
	andi r18,7
	ldi r19,0x80
	tst r18
	breq vm22_drawpixel_mask_ready
vm22_drawpixel_mask_loop:
	lsr r19
	dec r18
	brne vm22_drawpixel_mask_loop
vm22_drawpixel_mask_ready:

	ld r21,X

	cpi r20,2
	breq vm22_drawpixel_invert
	tst r20
	breq vm22_drawpixel_clear

	; set bit
	or r21,r19
	rjmp vm22_drawpixel_store

vm22_drawpixel_invert:
	eor r21,r19
	rjmp vm22_drawpixel_store

vm22_drawpixel_clear:
	mov r0,r19
	com r0
	and r21,r0

vm22_drawpixel_store:
	st X,r21

vm22_drawpixel_ret:
	clr r1
	ret


; ---------------------------------------------------------
; DrawFastHLine / ArduboyDrawFastHLine
; x=r25:r24, y=r23:r22, w=r20, color=r18
; ---------------------------------------------------------
.section .text.DrawFastHLine
DrawFastHLine:
ArduboyDrawFastHLine:
	push r10
	push r11
	push r12
	push r13
	push r14
	push r15

	movw r12,r24
	movw r10,r22
	mov r14,r20
	mov r15,r18

	tst r14
	breq vm22_hline_done

vm22_hline_loop:
	movw r24,r12
	movw r22,r10
	mov r20,r15
	call DrawPixel

	inc r12
	brne vm22_hline_no_carry
	inc r13
vm22_hline_no_carry:
	dec r14
	brne vm22_hline_loop

vm22_hline_done:
	pop r15
	pop r14
	pop r13
	pop r12
	pop r11
	pop r10
	ret


; ---------------------------------------------------------
; DrawFastVLine / ArduboyDrawFastVLine
; x=r25:r24, y=r23:r22, h=r20, color=r18
; ---------------------------------------------------------
.section .text.DrawFastVLine
DrawFastVLine:
ArduboyDrawFastVLine:
	push r10
	push r11
	push r12
	push r13
	push r14
	push r15

	movw r12,r24
	movw r10,r22
	mov r14,r20
	mov r15,r18

	tst r14
	breq vm22_vline_done

vm22_vline_loop:
	movw r24,r12
	movw r22,r10
	mov r20,r15
	call DrawPixel

	inc r10
	brne vm22_vline_no_y_carry
	inc r11
vm22_vline_no_y_carry:
	dec r14
	brne vm22_vline_loop

vm22_vline_done:
	pop r15
	pop r14
	pop r13
	pop r12
	pop r11
	pop r10
	ret


; ---------------------------------------------------------
; DrawBitmap / ArduboyDrawBitmap
; Native horizontal row-major bitmap (transparent 0 bits)
; x=r25:r24, y=r23:r22, bmp=r21:r20, w=r18, h=r16, color=r14
; bmp is PROGMEM pointer
; ---------------------------------------------------------
.section .text.DrawBitmap
DrawBitmap:
ArduboyDrawBitmap:
	push r2
	push r3
	push r4
	push r5
	push r6
	push r7
	push r8
	push r9
	push r10
	push r11
	push r12
	push r13
	push r14
	push r15
	push r16
	push r17

	clr r1

	movw r12,r24			; base x
	movw r10,r22			; current y
	movw r8,r20				; bitmap base (PROGMEM address)
	mov r15,r18				; width
	mov r17,r14				; color (BLACK/WHITE/INVERT)
	mov r14,r16				; rows remaining

	tst r15
	brne vm22_drawbitmap_check_h
	rjmp vm22_drawbitmap_done
vm22_drawbitmap_check_h:
	tst r14
	brne vm22_drawbitmap_calc_stride
	rjmp vm22_drawbitmap_done

	; r6 = stride = (w+7)>>3
vm22_drawbitmap_calc_stride:
	mov r16,r15
	subi r16,lo8(-(7))
	lsr r16
	lsr r16
	lsr r16
	mov r6,r16

vm22_drawbitmap_row_loop:
	; Z = src row pointer
	movw ZL,r8

	; x = base_x
	movw r2,r12

	; bits remaining in row
	mov r5,r15

	; bytes remaining
	mov r7,r6

vm22_drawbitmap_byte_loop:
	lpm r4,Z+				; PROGMEM byte
	ldi r16,8

vm22_drawbitmap_bit_loop:
	tst r5
	brne vm22_drawbitmap_have_bits
	rjmp vm22_drawbitmap_row_done
vm22_drawbitmap_have_bits:
	sbrs r4,7
	rjmp vm22_drawbitmap_skip_draw

	; DrawPixel(x, y, color)
	movw r24,r2
	movw r22,r10
	mov r20,r17
	call DrawPixel

vm22_drawbitmap_skip_draw:
	lsl r4

	inc r2
	brne vm22_drawbitmap_no_x_carry
	inc r3
vm22_drawbitmap_no_x_carry:

	dec r5
	dec r16
	brne vm22_drawbitmap_bit_loop

	dec r7
	brne vm22_drawbitmap_byte_loop

vm22_drawbitmap_row_done:
	; advance src base by stride
	add r8,r6
	adc r9,r1

	; next y
	inc r10
	brne vm22_drawbitmap_no_y_carry
	inc r11
vm22_drawbitmap_no_y_carry:

	dec r14
	brne vm22_drawbitmap_row_loop

vm22_drawbitmap_done:
	clr r1
	pop r17
	pop r16
	pop r15
	pop r14
	pop r13
	pop r12
	pop r11
	pop r10
	pop r9
	pop r8
	pop r7
	pop r6
	pop r5
	pop r4
	pop r3
	pop r2
	ret


; ---------------------------------------------------------
; DrawOverwriteRaw
; Native horizontal row-major bitmap (opaque overwrite)
; x=r25:r24, y=r23:r22, bmp=r21:r20, w=r18, h=r16
; bmp is PROGMEM pointer
; ---------------------------------------------------------
.section .text.DrawOverwriteRaw
DrawOverwriteRaw:
	push r4
	push r5
	push r6
	push r7
	push r8
	push r9
	push r10
	push r11
	push r12
	push r13
	push r14
	push r15
	push r16
	push r17

	clr r1

	movw r12,r24			; base x
	movw r10,r22			; current y
	movw r8,r20				; bitmap base (PROGMEM)
	mov r15,r18				; width
	mov r14,r16				; rows remaining

	tst r15
	brne vm22_overwrite_check_h
	rjmp vm22_overwrite_done
vm22_overwrite_check_h:
	tst r14
	brne vm22_overwrite_calc_stride
	rjmp vm22_overwrite_done

	; r17 = stride = (w+7)>>3
vm22_overwrite_calc_stride:
	mov r17,r15
	subi r17,lo8(-(7))
	lsr r17
	lsr r17
	lsr r17

vm22_overwrite_row_loop:
	; Z = src row
	movw ZL,r8

	; x = base_x
	movw r6,r12

	; pixels remaining
	mov r5,r15

	; bytes remaining
	mov r18,r17

vm22_overwrite_byte_loop:
	lpm r4,Z+				; PROGMEM byte
	ldi r16,8

vm22_overwrite_bit_loop:
	tst r5
	brne vm22_overwrite_have_bits
	rjmp vm22_overwrite_row_done
vm22_overwrite_have_bits:
	; color = (bit ? WHITE : BLACK)
	clr r20
	sbrc r4,7
	ldi r20,1

	movw r24,r6
	movw r22,r10
	call DrawPixel

	lsl r4

	inc r6
	brne vm22_overwrite_no_x_carry
	inc r7
vm22_overwrite_no_x_carry:

	dec r5
	dec r16
	brne vm22_overwrite_bit_loop

	dec r18
	brne vm22_overwrite_byte_loop

vm22_overwrite_row_done:
	; advance src base by stride
	add r8,r17
	adc r9,r1

	; next y
	inc r10
	brne vm22_overwrite_no_y_carry
	inc r11
vm22_overwrite_no_y_carry:

	dec r14
	brne vm22_overwrite_row_loop

vm22_overwrite_done:
	clr r1
	pop r17
	pop r16
	pop r15
	pop r14
	pop r13
	pop r12
	pop r11
	pop r10
	pop r9
	pop r8
	pop r7
	pop r6
	pop r5
	pop r4
	ret


; ---------------------------------------------------------
; SpritesDrawOverwrite(x,y,sprite,frame)
; sprite format (PROGMEM): [w][h][frame0...]
; (frame data is horizontal row-major, stride=(w+7)>>3, size=stride*h)
; x=r25:r24, y=r23:r22, spr=r21:r20, frame=r18
; ---------------------------------------------------------
.section .text.SpritesDrawOverwrite
SpritesDrawOverwrite:
	push r16
	push r17

	mov r27,r18				; frame index
	movw ZL,r20				; sprite base (PROGMEM)

	lpm r18,Z+				; width
	lpm r16,Z+				; height

	; stride = (w+7)>>3
	mov r19,r18
	subi r19,lo8(-(7))
	lsr r19
	lsr r19
	lsr r19

	; frame_bytes = stride * height
	mul r19,r16
	mov r20,r0
	mov r21,r1
	clr r1

	tst r27
	breq vm22_sow_ptr_ready
vm22_sow_frame_loop:
	add ZL,r20
	adc ZH,r21
	dec r27
	brne vm22_sow_frame_loop
vm22_sow_ptr_ready:

	; call DrawOverwriteRaw(x,y, ptr, w, h)
	mov r20,ZL
	mov r21,ZH
	call DrawOverwriteRaw

	pop r17
	pop r16
	ret


; ---------------------------------------------------------
; SpritesDrawPlusMask(x,y,sprite,frame)
; plus-mask format (PROGMEM), Arduboy-compatible:
; [w][h][ frame rows: img0,mask0,img1,mask1,... ] for each row
; row_span = stride*2, frame_bytes=row_span*h
;
; x=r25:r24, y=r23:r22, spr=r21:r20, frame=r18
; ---------------------------------------------------------
.section .text.SpritesDrawPlusMask
SpritesDrawPlusMask:
	push r2
	push r3
	push r4
	push r5
	push r6
	push r7
	push r8
	push r9
	push r10
	push r11
	push r12
	push r13
	push r14
	push r15
	push r16
	push r17

	clr r1

	movw r12,r24			; base x
	movw r10,r22			; current y

	movw ZL,r20				; sprite base (PROGMEM)
	mov r17,r18				; frame index

	lpm r15,Z+				; width
	lpm r16,Z+				; height

	tst r15
	brne vm22_spm_check_h
	rjmp vm22_spm_done
vm22_spm_check_h:
	tst r16
	brne vm22_spm_calc_sizes
	rjmp vm22_spm_done

vm22_spm_calc_sizes:
	; stride = (w+7)>>3 -> r2
	mov r18,r15
	subi r18,lo8(-(7))
	lsr r18
	lsr r18
	lsr r18
	mov r2,r18

	; row_span = stride*2 -> r3
	mov r3,r2
	lsl r3

	; frame_bytes = row_span * height -> r21:r20
	mul r3,r16
	mov r20,r0
	mov r21,r1
	clr r1

	tst r17
	breq vm22_spm_frame_ready
vm22_spm_frame_loop:
	add ZL,r20
	adc ZH,r21
	dec r17
	brne vm22_spm_frame_loop

vm22_spm_frame_ready:
	movw r6,ZL				; current row ptr (PROGMEM)
	mov r14,r16				; rows remaining

vm22_spm_row_loop:
	movw ZL,r6				; src row
	movw r8,r12				; x
	mov r5,r15				; pixels remaining

	; pairs count = stride
	mov r2,r3
	lsr r2

vm22_spm_byte_loop:
	lpm r4,Z+				; img
	lpm r17,Z+				; mask
	ldi r16,8

vm22_spm_bit_loop:
	tst r5
	brne vm22_spm_have_bits
	rjmp vm22_spm_row_done
vm22_spm_have_bits:
	sbrc r4,7
	rjmp vm22_spm_set
	sbrc r17,7
	rjmp vm22_spm_clear
	rjmp vm22_spm_after

vm22_spm_set:
	movw r24,r8
	movw r22,r10
	ldi r20,1
	call DrawPixel
	rjmp vm22_spm_after

vm22_spm_clear:
	movw r24,r8
	movw r22,r10
	clr r20
	call DrawPixel

vm22_spm_after:
	lsl r4
	lsl r17

	inc r8
	brne vm22_spm_no_x_carry
	inc r9
vm22_spm_no_x_carry:

	dec r5
	dec r16
	brne vm22_spm_bit_loop

	dec r2
	brne vm22_spm_byte_loop

vm22_spm_row_done:
	add r6,r3
	adc r7,r1

	inc r10
	brne vm22_spm_no_y_carry
	inc r11
vm22_spm_no_y_carry:

	dec r14
	brne vm22_spm_row_loop

vm22_spm_done:
	clr r1
	pop r17
	pop r16
	pop r15
	pop r14
	pop r13
	pop r12
	pop r11
	pop r10
	pop r9
	pop r8
	pop r7
	pop r6
	pop r5
	pop r4
	pop r3
	pop r2
	ret


; ---------------------------------------------------------
; ArduboyFillRect(x,y,w,h,color)
; x=r25:r24, y=r23:r22, w=r20, h=r18, color=r16
; ---------------------------------------------------------
.section .text.ArduboyFillRect
ArduboyFillRect:
	push r10
	push r11
	push r12
	push r13
	push r14
	push r15
	push r16
	push r17

	movw r12,r24
	movw r10,r22
	mov r14,r20
	mov r15,r18
	mov r17,r16

	tst r14
	breq vm22_fillrect_done
	tst r15
	breq vm22_fillrect_done

vm22_fillrect_row_loop:
	movw r24,r12
	movw r22,r10
	mov r20,r14
	mov r18,r17
	call DrawFastHLine

	inc r10
	brne vm22_fillrect_no_carry
	inc r11
vm22_fillrect_no_carry:
	dec r15
	brne vm22_fillrect_row_loop

vm22_fillrect_done:
	pop r17
	pop r16
	pop r15
	pop r14
	pop r13
	pop r12
	pop r11
	pop r10
	ret


; ---------------------------------------------------------
; ArduboyDrawRect(x,y,w,h,color)
; x=r25:r24, y=r23:r22, w=r20, h=r18, color=r16
; ---------------------------------------------------------
.section .text.ArduboyDrawRect
ArduboyDrawRect:
	push r10
	push r11
	push r12
	push r13
	push r14
	push r15
	push r16
	push r17

	movw r12,r24
	movw r10,r22
	mov r14,r20
	mov r15,r18
	mov r17,r16

	tst r14
	breq vm22_drawrect_done
	tst r15
	breq vm22_drawrect_done

	; top
	movw r24,r12
	movw r22,r10
	mov r20,r14
	mov r18,r17
	call DrawFastHLine

	; bottom if h>1
	mov r16,r15
	cpi r16,2
	brlo vm22_drawrect_check_sides

	movw r24,r12
	movw r22,r10
	mov r16,r15
	dec r16
	add r22,r16
	adc r23,r1
	mov r20,r14
	mov r18,r17
	call DrawFastHLine

vm22_drawrect_check_sides:
	; no vertical interior if h<=2
	mov r16,r15
	cpi r16,3
	brlo vm22_drawrect_done

	; left interior
	movw r24,r12
	movw r22,r10
	subi r22,lo8(-(1))
	sbci r23,hi8(-(1))
	mov r20,r15
	subi r20,2
	mov r18,r17
	call DrawFastVLine

	; right interior if w>1
	mov r16,r14
	cpi r16,2
	brlo vm22_drawrect_done

	movw r24,r12
	mov r16,r14
	dec r16
	add r24,r16
	adc r25,r1

	movw r22,r10
	subi r22,lo8(-(1))
	sbci r23,hi8(-(1))
	mov r20,r15
	subi r20,2
	mov r18,r17
	call DrawFastVLine

vm22_drawrect_done:
	pop r17
	pop r16
	pop r15
	pop r14
	pop r13
	pop r12
	pop r11
	pop r10
	ret


; ---------------------------------------------------------
; ArduboyPrintChar5x7 (actually 6x8 cell from font6x8_h)
; Transparent if (textColor == textBackground), else background fill.
;
; Input:
;	r20 = character code (byte)
;
; FIXED:
;	- This routine uses r2-r9 (call-saved). It MUST push/pop them.
; ---------------------------------------------------------
.section .text.ArduboyPrintChar5x7
ArduboyPrintChar5x7:
	push r2
	push r3
	push r4
	push r5
	push r6
	push r7
	push r8

	push r10
	push r11
	push r12
	push r13
	push r14
	push r15
	push r16
	push r17
	push r18
	push r19
	push r28
	push r29
	push r30
	push r31

	clr r1

	; ignore '\r'
	cpi r20,13
	brne vm22_pc_not_cr
	rjmp vm22_pc_done

vm22_pc_not_cr:
	; handle '\n'
	cpi r20,10
	brne vm22_pc_draw

	; cursor_x = 0
	sts arduboy_cursor_x,   r1
	sts arduboy_cursor_x+1, r1

	; cursor_y += 8
	lds r16,arduboy_cursor_y
	lds r17,arduboy_cursor_y+1
	subi r16,lo8(-(8))
	sbci r17,hi8(-(8))
	sts arduboy_cursor_y,   r16
	sts arduboy_cursor_y+1, r17
	rjmp vm22_pc_done


vm22_pc_draw:
	; load cursor
	lds r12,arduboy_cursor_x
	lds r13,arduboy_cursor_x+1
	lds r10,arduboy_cursor_y
	lds r11,arduboy_cursor_y+1

	; bounds guard (6x8 cell) -- LONG BRANCH FIX
	tst r13
	breq 1f
	rjmp vm22_pc_advance_only
1:
	tst r11
	breq 2f
	rjmp vm22_pc_advance_only
2:
	mov r16,r12
	cpi r16,123				; x <= 122
	brlo 3f
	rjmp vm22_pc_advance_only
3:
	mov r16,r10
	cpi r16,57				; y <= 56
	brlo 4f
	rjmp vm22_pc_advance_only
4:

	; shift = x & 7 -> r21
	mov r21,r12
	andi r21,7

	; Y = &sBuffer[(y * 16) + (x >> 3)]
	ldi YL,lo8(sBuffer)
	ldi YH,hi8(sBuffer)

	; add y * 16
	mov r16,r10
	mov r17,r10
	lsr r17
	lsr r17
	lsr r17
	lsr r17
	lsl r16
	lsl r16
	lsl r16
	lsl r16
	add YL,r16
	adc YH,r17

	; add x >> 3
	mov r16,r12
	lsr r16
	lsr r16
	lsr r16
	add YL,r16
	adc YH,r1

	; Z = &font6x8_h[ch * 8]
	ldi ZL,lo8(font6x8_h)
	ldi ZH,hi8(font6x8_h)

	clr r17
	mov r16,r20
	lsl r16
	rol r17
	lsl r16
	rol r17
	lsl r16
	rol r17
	add ZL,r16
	adc ZH,r17

	; load text colors
	lds r18,text_color		; r18 = fg (0/1/2)
	lds r19,text_bg			; r19 = bg (0/1/2)

	; 8 rows
	ldi r17,8				; row counter in r17

vm22_pc_row_loop:
	lpm r14,Z+				; glyph row bits in bits 7..2

	; decide if bg fill is enabled: (bg != fg)
	mov r16,r19
	cp r16,r18
	breq vm22_pc_bg_off
	ldi r16,1
	rjmp vm22_pc_bg_flag
vm22_pc_bg_off:
	clr r16
vm22_pc_bg_flag:
	; r16 = bg_enabled (0/1)

	; aligned?
	tst r21
	breq vm22_pc_aligned

	; -------------------------
	; unaligned (spans 2 bytes)
	; -------------------------

	; compute cell masks from 0xFC with shift
	ldi r22,0xFC
	mov r15,r22				; cell bits (6 pixels)
	clr r0						; cell_right
	mov r8,r21					; shift counter
vm22_pc_cell_shift:
	lsr r15
	ror r0
	dec r8
	brne vm22_pc_cell_shift
	; cellLeft = r15, cellRight = r0

	; compute glyph masks from r14 with same shift
	mov r2,r14					; glyphLeft temp
	clr r3						; glyphRight
	mov r8,r21
vm22_pc_glyph_shift:
	lsr r2
	ror r3
	dec r8
	brne vm22_pc_glyph_shift
	; glyphLeft = r2, glyphRight = r3

	; ----- apply background (if enabled) -----
	tst r16
	breq vm22_pc_draw_glyph_unaligned

	; first byte background
	ld r4,Y
	mov r5,r15					; cellLeft mask
	mov r6,r19					; bg color
	rcall vm22_apply_color_mask
	st Y,r4

	; second byte background
	ldd r4,Y+1
	mov r5,r0					; cellRight mask
	mov r6,r19
	rcall vm22_apply_color_mask
	std Y+1,r4

vm22_pc_draw_glyph_unaligned:
	; ----- apply glyph with text_color -----

	; first byte glyph
	ld r4,Y
	mov r5,r2					; glyphLeft
	mov r6,r18					; fg color
	rcall vm22_apply_color_mask
	st Y,r4

	; second byte glyph
	ldd r4,Y+1
	mov r5,r3					; glyphRight
	mov r6,r18
	rcall vm22_apply_color_mask
	std Y+1,r4

	rjmp vm22_pc_next_row


vm22_pc_aligned:
	; -------------------------
	; aligned (single byte)
	; -------------------------

	; background fill if enabled (mask=0xFC)
	tst r16
	breq vm22_pc_draw_glyph_aligned

	ld r4,Y
	ldi r22,0xFC
	mov r15,r22
	mov r6,r19
	rcall vm22_apply_color_mask
	st Y,r4

vm22_pc_draw_glyph_aligned:
	; glyph apply (mask=r14)
	ld r4,Y
	mov r5,r14
	mov r6,r18
	rcall vm22_apply_color_mask
	st Y,r4


vm22_pc_next_row:
	; next framebuffer row (+=16)
	subi YL,lo8(-(VM22_STRIDE))
	sbci YH,hi8(-(VM22_STRIDE))

	dec r17
	brne vm22_pc_row_loop


vm22_pc_advance_only:
	; cursor_x += 6
	lds r16,arduboy_cursor_x
	lds r17,arduboy_cursor_x+1
	subi r16,lo8(-(6))
	sbci r17,hi8(-(6))
	sts arduboy_cursor_x,   r16
	sts arduboy_cursor_x+1, r17

vm22_pc_done:
	pop r31
	pop r30
	pop r29
	pop r28
	pop r19
	pop r18
	pop r17
	pop r16
	pop r15
	pop r14
	pop r13
	pop r12
	pop r11
	pop r10

	pop r8
	pop r7
	pop r6
	pop r5
	pop r4
	pop r3
	pop r2
	ret


; ---------------------------------------------------------
; vm22_apply_color_mask
; Apply color op (r6) to byte (r4) under mask (r5)
; r6: 0 clear, 1 set, 2 invert
; Destroys: r0
; Returns: r4 updated
; ---------------------------------------------------------
vm22_apply_color_mask:
	mov r24,r6
	cpi r24,2
	breq vm22_acm_invert
	tst r24
	breq vm22_acm_clear

	; set
	or r4,r5
	ret

vm22_acm_invert:
	eor r4,r5
	ret

vm22_acm_clear:
	mov r0,r5
	com r0
	and r4,r0
	ret


; ---------------------------------------------------------
; ArduboyPrint(text)
; r25:r24 = char* (RAM)
; ---------------------------------------------------------
.section .text.ArduboyPrint
ArduboyPrint:
	push r26
	push r27

	movw XL,r24
vm22_print_loop:
	ld r20,X+
	tst r20
	breq vm22_print_done
	call ArduboyPrintChar5x7
	rjmp vm22_print_loop
vm22_print_done:
	pop r27
	pop r26
	ret


; ---------------------------------------------------------
; ArduboyPrintU8(value)
; r24=value
; ---------------------------------------------------------
.section .text.ArduboyPrintU8
ArduboyPrintU8:
	push r16
	push r17
	push r18
	push r19

	mov r16,r24
	clr r17				; hundreds
	clr r18				; tens

vm22_printu8_hund_loop:
	cpi r16,100
	brlo vm22_printu8_tens_start
	subi r16,100
	inc r17
	rjmp vm22_printu8_hund_loop

vm22_printu8_tens_start:
	cpi r16,10
	brlo vm22_printu8_emit

vm22_printu8_tens_loop:
	cpi r16,10
	brlo vm22_printu8_emit
	subi r16,10
	inc r18
	rjmp vm22_printu8_tens_loop

vm22_printu8_emit:
	tst r17
	breq vm22_printu8_check_tens
	mov r20,r17
	subi r20,lo8(-'0')
	call ArduboyPrintChar5x7

vm22_printu8_check_tens:
	tst r17
	brne vm22_printu8_emit_tens
	tst r18
	breq vm22_printu8_emit_ones

vm22_printu8_emit_tens:
	mov r20,r18
	subi r20,lo8(-'0')
	call ArduboyPrintChar5x7

vm22_printu8_emit_ones:
	mov r20,r16
	subi r20,lo8(-'0')
	call ArduboyPrintChar5x7

	pop r19
	pop r18
	pop r17
	pop r16
	ret


; ---------------------------------------------------------
; ArduboyPrintU16(value)
; r25:r24 = value
; prints unsigned decimal 0..65535
; ---------------------------------------------------------
.section .text.ArduboyPrintU16
ArduboyPrintU16:
	push r16
	push r17
	push r18
	push r19
	push r20
	push r21

	movw r16,r24		; remaining value
	clr r19				; emitted flag

	; 10000
	ldi r20,lo8(10000)
	ldi r21,hi8(10000)
	rcall vm22_printu16_digit

	; 1000
	ldi r20,lo8(1000)
	ldi r21,hi8(1000)
	rcall vm22_printu16_digit

	; 100
	ldi r20,lo8(100)
	ldi r21,hi8(100)
	rcall vm22_printu16_digit

	; 10
	ldi r20,lo8(10)
	ldi r21,hi8(10)
	rcall vm22_printu16_digit

	; ones
	mov r20,r16
	subi r20,lo8(-'0')
	call ArduboyPrintChar5x7

	pop r21
	pop r20
	pop r19
	pop r18
	pop r17
	pop r16
	ret

; ---------------------------------------------------------
; vm22_printu16_digit
; in:
;	r17:r16 = remaining value
;	r21:r20 = divisor
;	r19 = emitted flag
; out:
;	r17:r16 = remainder
;	r19 updated if digit emitted
; destroys:
;	r18, r20
; ---------------------------------------------------------
vm22_printu16_digit:
	clr r18

vm22_printu16_digit_loop:
	cp  r16,r20
	cpc r17,r21
	brlo vm22_printu16_digit_done

	sub r16,r20
	sbc r17,r21
	inc r18
	rjmp vm22_printu16_digit_loop

vm22_printu16_digit_done:
	tst r19
	brne vm22_printu16_emit
	tst r18
	breq vm22_printu16_digit_ret

vm22_printu16_emit:
	mov r20,r18
	subi r20,lo8(-'0')
	call ArduboyPrintChar5x7
	ldi r19,1

vm22_printu16_digit_ret:
	ret


; ---------------------------------------------------------
; ArduboyDrawLine(x0,y0,x1,y1,color)
; x0=r25:r24, y0=r23:r22, x1=r21:r20, y1=r19:r18, color=r16
; ---------------------------------------------------------
.section .text.ArduboyDrawLine
ArduboyDrawLine:
	push r2
	push r3
	push r4
	push r5
	push r6
	push r7
	push r8
	push r9
	push r10
	push r11
	push r12
	push r13
	push r14
	push r15
	push r16
	push r17
	push r28
	push r29
	push r30

	clr r1

	movw r12,r24		; x0
	movw r10,r22		; y0
	movw r8,r20			; x1
	movw r6,r18			; y1
	mov r30,r16			; color

	; dx = abs(x1 - x0), sx = (x0 < x1) ? +1 : -1
	cp r12,r8
	cpc r13,r9
	brlt vm22_line_x_inc

	movw r14,r12
	sub r14,r8
	sbc r15,r9
	clr r2
	dec r2
	clr r3
	dec r3
	rjmp vm22_line_x_done

vm22_line_x_inc:
	movw r14,r8
	sub r14,r12
	sbc r15,r13
	clr r2
	inc r2
	clr r3

vm22_line_x_done:
	; absdy = abs(y1 - y0), sy = (y0 < y1) ? +1 : -1
	cp r10,r6
	cpc r11,r7
	brlt vm22_line_y_inc

	movw r4,r10
	sub r4,r6
	sbc r5,r7
	ldi r28,0xff
	ldi r29,0xff
	rjmp vm22_line_y_abs_done

vm22_line_y_inc:
	movw r4,r6
	sub r4,r10
	sbc r5,r11
	ldi r28,1
	clr r29

vm22_line_y_abs_done:
	; dy = -absdy
	com r4
	com r5
	inc r4
	brne vm22_line_dy_neg_done
	inc r5
vm22_line_dy_neg_done:

	; err = dx + dy
	movw r16,r14
	add r16,r4
	adc r17,r5

vm22_line_loop:
	movw r24,r12
	movw r22,r10
	mov r20,r30
	call DrawPixel

	cp r12,r8
	cpc r13,r9
	brne vm22_line_not_done
	cp r10,r6
	cpc r11,r7
	breq vm22_line_done

vm22_line_not_done:
	; e2 = 2 * err
	movw r24,r16
	lsl r24
	rol r25

	; if (e2 >= dy) { err += dy; x0 += sx; }
	cp r24,r4
	cpc r25,r5
	brlt vm22_line_skip_x
	add r16,r4
	adc r17,r5
	add r12,r2
	adc r13,r3

vm22_line_skip_x:
	; if (e2 <= dx) { err += dx; y0 += sy; }
	cp r14,r24
	cpc r15,r25
	brlt vm22_line_skip_y
	add r16,r14
	adc r17,r15
	add r10,r28
	adc r11,r29

vm22_line_skip_y:
	rjmp vm22_line_loop

vm22_line_done:
	pop r30
	pop r29
	pop r28
	pop r17
	pop r16
	pop r15
	pop r14
	pop r13
	pop r12
	pop r11
	pop r10
	pop r9
	pop r8
	pop r7
	pop r6
	pop r5
	pop r4
	pop r3
	pop r2
	ret

; ---------------------------------------------------------
; ArduboyDrawCircle(x,y,r,color)
; x=r25:r24, y=r23:r22, r=r20, color=r18
; ---------------------------------------------------------
.section .text.ArduboyDrawCircle
ArduboyDrawCircle:
	push r10
	push r11
	push r12
	push r13
	push r14
	push r15
	push r16
	push r17
	push r18
	clr r1

	movw r12,r24
	movw r10,r22
	clr r14
	mov r15,r20
	mov r17,r18

	mov r16,r15
	lsl r16
	neg r16
	subi r16,lo8(-(3))

vm22_drawcircle_loop:
	rcall vm22_drawcircle_plot8

	tst r16
	brmi vm22_drawcircle_d_neg

	mov r18,r14
	sub r18,r15
	lsl r18
	lsl r18
	subi r18,lo8(-(10))
	add r16,r18
	dec r15
	rjmp vm22_drawcircle_step_x

vm22_drawcircle_d_neg:
	mov r18,r14
	lsl r18
	lsl r18
	subi r18,lo8(-(6))
	add r16,r18

vm22_drawcircle_step_x:
	inc r14
	cp r15,r14
	brsh vm22_drawcircle_loop

	pop r18
	pop r17
	pop r16
	pop r15
	pop r14
	pop r13
	pop r12
	pop r11
	pop r10
	ret

vm22_drawcircle_plot8:
	; (cx+x, cy+y)
	movw r24,r12
	add r24,r14
	adc r25,r1
	movw r22,r10
	add r22,r15
	adc r23,r1
	mov r20,r17
	call DrawPixel

	; (cx-x, cy+y)
	movw r24,r12
	sub r24,r14
	sbc r25,r1
	movw r22,r10
	add r22,r15
	adc r23,r1
	mov r20,r17
	call DrawPixel

	; (cx+x, cy-y)
	movw r24,r12
	add r24,r14
	adc r25,r1
	movw r22,r10
	sub r22,r15
	sbc r23,r1
	mov r20,r17
	call DrawPixel

	; (cx-x, cy-y)
	movw r24,r12
	sub r24,r14
	sbc r25,r1
	movw r22,r10
	sub r22,r15
	sbc r23,r1
	mov r20,r17
	call DrawPixel

	; (cx+y, cy+x)
	movw r24,r12
	add r24,r15
	adc r25,r1
	movw r22,r10
	add r22,r14
	adc r23,r1
	mov r20,r17
	call DrawPixel

	; (cx-y, cy+x)
	movw r24,r12
	sub r24,r15
	sbc r25,r1
	movw r22,r10
	add r22,r14
	adc r23,r1
	mov r20,r17
	call DrawPixel

	; (cx+y, cy-x)
	movw r24,r12
	add r24,r15
	adc r25,r1
	movw r22,r10
	sub r22,r14
	sbc r23,r1
	mov r20,r17
	call DrawPixel

	; (cx-y, cy-x)
	movw r24,r12
	sub r24,r15
	sbc r25,r1
	movw r22,r10
	sub r22,r14
	sbc r23,r1
	mov r20,r17
	call DrawPixel

	ret

; ---------------------------------------------------------
; ArduboyFillCircle(x,y,r,color)
; x=r25:r24, y=r23:r22, r=r20, color=r18
; ---------------------------------------------------------
.section .text.ArduboyFillCircle
ArduboyFillCircle:
	push r10
	push r11
	push r12
	push r13
	push r14
	push r15
	push r16
	push r17
	push r18
	push r19

	clr r1

	movw r12,r24
	movw r10,r22
	clr r14
	mov r15,r20
	mov r17,r18

	mov r16,r15
	lsl r16
	neg r16
	subi r16,lo8(-(3))

vm22_fillcircle_loop:
	rcall vm22_fillcircle_spans

	tst r16
	brmi vm22_fillcircle_d_neg

	mov r18,r14
	sub r18,r15
	lsl r18
	lsl r18
	subi r18,lo8(-(10))
	add r16,r18
	dec r15
	rjmp vm22_fillcircle_step_x

vm22_fillcircle_d_neg:
	mov r18,r14
	lsl r18
	lsl r18
	subi r18,lo8(-(6))
	add r16,r18

vm22_fillcircle_step_x:
	inc r14
	cp r15,r14
	brsh vm22_fillcircle_loop

	pop r19
	pop r18
	pop r17
	pop r16
	pop r15
	pop r14
	pop r13
	pop r12
	pop r11
	pop r10
	ret

vm22_fillcircle_spans:
	; row: cy + xoff, xstart = cx - yoff, width = 2*yoff + 1
	movw r24,r12
	sub r24,r15
	sbc r25,r1
	movw r22,r10
	add r22,r14
	adc r23,r1
	mov r20,r15
	lsl r20
	inc r20
	mov r18,r17
	call DrawFastHLine

	; row: cy - xoff, xstart = cx - yoff, width = 2*yoff + 1
	movw r24,r12
	sub r24,r15
	sbc r25,r1
	movw r22,r10
	sub r22,r14
	sbc r23,r1
	mov r20,r15
	lsl r20
	inc r20
	mov r18,r17
	call DrawFastHLine

	; row: cy + yoff, xstart = cx - xoff, width = 2*xoff + 1
	movw r24,r12
	sub r24,r14
	sbc r25,r1
	movw r22,r10
	add r22,r15
	adc r23,r1
	mov r20,r14
	lsl r20
	inc r20
	mov r18,r17
	call DrawFastHLine

	; row: cy - yoff, xstart = cx - xoff, width = 2*xoff + 1
	movw r24,r12
	sub r24,r14
	sbc r25,r1
	movw r22,r10
	sub r22,r15
	sbc r23,r1
	mov r20,r14
	lsl r20
	inc r20
	mov r18,r17
	call DrawFastHLine

	ret

; ---------------------------------------------------------
; PROGMEM assets (font6x8_h, logos, etc.)
; Put them in gfx.inc so you can add logo data too.
; gfx.inc must define: font6x8_h:
; ---------------------------------------------------------
.section .progmem.data
#include "gfx.inc"


.section .text
; ---------------------------------------------------------
; Standard mode hooks
; ---------------------------------------------------------
DisplayLogo:
VideoModeVsync:
InitializeVideoMode:
	ret