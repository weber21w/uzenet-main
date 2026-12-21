/*
 * RoadDemo: the time-critical part of turning a row into runs
 *
 * A row is two lists of runs, each run a pair (x where it starts, colour),
 * ending with x = SCREEN_W:
 *   eb[]   the base: sky and hills, or the road and grass, left to right
 *   ovp    the overlay: objects and the car, TRANSPARENT where none is drawn.
 *          Two buffers, ov_a and ov_b: paint_block writes the new overlay
 *          into the one not in use and then switches ovp to it.
 */
#include <avr/io.h>
#include "videoMode/videoMode.def.h"
#define BODY	0x03	/* the race cars' placeholder colours(data.inc; RoadDemo.c checks) */
#define BODY_DK	0x04

#define TRANSPARENT	0x01
#define MAXO		24

.global emit_row
.global paint_block
.global ov_a
.global ov_b
.global ovp
.global no
.global sprite_row
.global sprites_row

.section .bss
	ov_a:	.space 2*MAXO+2
	ov_b:	.space 2*MAXO+2
	ovp:	.space 2	;the overlay in use
	no:	.space 1	;its runs
	blk_buf:.space 2*MAXO+1	;the block sprite_row builds

.section .text

;*************************************************
; u8 *emit_row(u8 *p)
; Merges the overlay over the base and writes the row at p in the video
; mode's format: count, then (colour, length-1) pairs. Runs of the same
; colour are joined and a 1 pixel run joins the one before it, as the mode
; needs runs of 2 pixels or more. Returns the end of the row.
;
;   X  output    Y  overlay run    Z  base run
;   r18 x  r19 end of the overlay run  r20 colour and r21 length being built
;   r22 a pixel carried to the next run  r23 runs written  r24:r25 p
;*************************************************
emit_row:
	push r16
	push r17
	push r28
	push r29
	movw XL,r24
	adiw XL,1
	ldi  ZL,lo8(eb)
	ldi  ZH,hi8(eb)
	lds  YL,ovp
	lds  YH,ovp+1
	clr  r18
	clr  r21
	clr  r22
	clr  r23

emit_overlay:
	ldd  r19,Y+2			;where this overlay run ends
	ldd  r16,Y+1
	cpi  r16,TRANSPARENT
	breq emit_through
	;opaque: the overlay's colour, then skip the base runs it covers
	mov  r17,r19
	sub  r17,r18
	rcall put
	mov  r18,r19
	cpi  r18,SCREEN_W
	breq emit_done
emit_skip:
	ldd  r16,Z+2
	cp   r18,r16
	brlo emit_next
	adiw ZL,2
	rjmp emit_skip

emit_through:
	;transparent: the base runs show through up to the end of this one
	ldd  r0,Z+2
	cp   r19,r0
	brsh 1f
	mov  r0,r19			;r0 = min(base run end, overlay run end)
1:	ldd  r16,Z+1
	mov  r17,r0
	sub  r17,r18
	rcall put
	mov  r18,r0
	ldd  r16,Z+2
	cp   r18,r16
	brlo 2f
	adiw ZL,2			;this base run is done
2:	cp   r18,r19
	brlo emit_through

emit_next:
	adiw YL,2
	cpi  r18,SCREEN_W
	brlo emit_overlay

emit_done:
	st   X+,r20			;the last run
	dec  r21
	st   X+,r21
	inc  r23
	movw ZL,r24
	st   Z,r23			;the count
	movw r24,XL
	pop  r29
	pop  r28
	pop  r17
	pop  r16
	ret

;Add r17 pixels of colour r16 to the row
put:
	add  r17,r22
	clr  r22
	tst  r17
	breq put_end
	tst  r21
	breq put_first
	cp   r16,r20
	brne put_other
	add  r21,r17			;the same colour: longer
	ret
put_other:
	cpi  r17,1
	brne put_flush
	inc  r21			;1 pixel: the run before takes it
	ret
put_flush:
	st   X+,r20
	dec  r21
	st   X+,r21
	inc  r23
	mov  r20,r16
	mov  r21,r17
	ret
put_first:
	cpi  r17,1
	brne 1f
	ldi  r22,1			;1 pixel at the start: give it to the next run
	ret
1:	mov  r20,r16
	mov  r21,r17
put_end:
	ret

;*************************************************
; void paint_block(const u8 *blk, u8 k)
; Paints k runs over the overlay: blk is x0, c0, x1, c1, ... xk, the runs in
; order inside 0..SCREEN_W. Empty runs are skipped. If the overlay would
; need more than MAXO runs the block is left out.
;
;   X  block    Z  old overlay    Y  new overlay
;   r18 a, r19 b: the block's ends    r20 runs written    r24:r25 new overlay
;*************************************************
paint_block:
	push r16
	push r17
	push r28
	push r29
	movw XL,r24
	ld   r18,X			;a
	movw ZL,r24
	add  ZL,r22
	adc  ZH,r1
	add  ZL,r22
	adc  ZH,r1
	ld   r19,Z			;b = blk[2k]
	cp   r18,r19
	brlo 2f
	rjmp paint_ret			;empty
2:
	lds  ZL,ovp
	lds  ZH,ovp+1
	ldi  YL,lo8(ov_a)		;write into the other buffer
	ldi  YH,hi8(ov_a)
	cp   ZL,YL
	cpc  ZH,YH
	brne 1f
	ldi  YL,lo8(ov_b)
	ldi  YH,hi8(ov_b)
1:	movw r24,YL
	clr  r20

paint_prefix:				;the runs that end at or before a
	ldd  r16,Z+2
	cp   r18,r16
	brlo paint_head
	ld   r16,Z+
	st   Y+,r16
	ld   r16,Z+
	st   Y+,r16
	inc  r20
	rjmp paint_prefix
paint_head:				;the start of the run a falls in
	ld   r16,Z
	cp   r16,r18
	brsh paint_block_runs
	st   Y+,r16
	ldd  r16,Z+1
	st   Y+,r16
	inc  r20
paint_block_runs:
	ld   r16,X+
	ld   r17,X+
	ld   r21,X
	cp   r16,r21
	brsh 1f				;empty
	cpi  r20,MAXO
	brlo 3f
	rjmp paint_ret			;too busy
3:	st   Y+,r16
	st   Y+,r17
	inc  r20
1:	dec  r22
	brne paint_block_runs

paint_find_end:				;the run b falls in
	ldd  r16,Z+2
	cp   r16,r19
	brsh paint_tail
	adiw ZL,2
	rjmp paint_find_end
paint_tail:				;the rest of that run after b
	cp   r19,r16
	brsh 1f
	cpi  r20,MAXO
	brlo 3f
	rjmp paint_ret			;too busy
3:	st   Y+,r19
	ldd  r17,Z+1
	st   Y+,r17
	inc  r20
1:	adiw ZL,2
paint_rest:				;the runs after it
	ld   r16,Z+
	cpi  r16,SCREEN_W
	breq paint_end
	cpi  r20,MAXO
	brlo 3f
	rjmp paint_ret			;too busy
3:	st   Y+,r16
	ld   r17,Z+
	st   Y+,r17
	inc  r20
	rjmp paint_rest
paint_end:
	st   Y,r16			;SCREEN_W ends the list
	sts  ovp,r24
	sts  ovp+1,r25
	sts  no,r20
paint_ret:
	pop  r29
	pop  r28
	pop  r17
	pop  r16
	ret

;*************************************************
; void sprite_row(const Sprite *s, u8 r)
; Paints screen row r of a scaled sprite over the overlay: each stretch of
; opaque runs as one block. A small sprite (lod) is drawn as one colour, its
; widest run, from its first opaque pixel to its last.
;
; Sprite(RoadDemo.c): art 0, rows 2, x0 4, top 6, h 8, sx 9, sy 11, lod 13
;
;   r2:r3 x0   r4:r5 sx   r6 runs left   r7 art pixels so far
;   r8:r9 where this run starts on screen   r10 runs in the block (lod: 1
;   once the first opaque run is seen)   r11 lod   r12, r13 widest run, its
;   colour   r14:r15 first opaque pixel   r16:r17 the end of the last one
;   Y  the block being built    Z  the art(flash)
;*************************************************
#define SP_SPR	0	/* index into sprite_art(flash: 2 pointers, art and rows) */
#define SP_X0	1
#define SP_TOP	3
#define SP_SX	6
#define SP_SY	8
#define SP_LOD	10
#define SP_BODY	11	/* a race car: its colours replace the placeholders */

sprite_row:
	rcall sr_push
	rcall sr_core
	rjmp sr_pop

;*************************************************
; void sprites_row(const u8 *act, u8 n, u8 r)
; sprite_row for sprites[act[0..n-1]] in turn, with the registers saved
; once for the row, and each race car's colours looked up(car_col)
;*************************************************
#define SPRITE_SIZE 12
sprites_row:
	tst  r22
	brne 1f
	ret
1:	rcall sr_push
	movw r2,r24			;act
spr_next:
	movw XL,r2
	ld   r18,X+			;this sprite
	push XL				;the rest, kept over sr_core
	push XH
	push r22
	push r20
	ldi  r19,SPRITE_SIZE
	mul  r18,r19
	movw ZL,r0
	clr  r1
	subi ZL,lo8(-(sprites))
	sbci ZH,hi8(-(sprites))
	ldd  r18,Z+SP_BODY
	tst  r18
	breq 2f
	movw r24,ZL			;a race car: its colours
	ldi  ZL,lo8(car_col-2)
	ldi  ZH,hi8(car_col-2)
	lsl  r18
	add  ZL,r18
	adc  ZH,r1
	lpm  r18,Z+
	sts  body_col,r18
	lpm  r18,Z
	sts  body_dk,r18
	movw ZL,r24
2:	movw r24,ZL
	mov  r22,r20
	rcall sr_core
	pop  r20
	pop  r22
	pop  r3
	pop  r2
	dec  r22
	brne spr_next
	rjmp sr_pop

sr_push:				;saves r2-r17, r28, r29 under the caller's return
	pop  r27			;this call's return(big endian on the stack)
	pop  r26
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
	push r26
	push r27
	ret

sr_core:
	movw ZL,r24
	ldd  r18,Z+SP_TOP
	mov  r19,r22
	sub  r19,r18			;rows into the sprite
	ldd  r20,Z+SP_SY
	ldd  r21,Z+SP_SY+1
	mul  r19,r20			;art row = rows * sy >> 8
	mov  r18,r1
	mul  r19,r21
	add  r18,r0
	clr  r1
	ldd  r2,Z+SP_X0
	ldd  r3,Z+SP_X0+1
	ldd  r4,Z+SP_SX
	ldd  r5,Z+SP_SX+1
	ldd  r11,Z+SP_LOD
	clt
	ldd  r24,Z+SP_BODY
	tst  r24
	breq 1f
	set				;T: a race car(nothing below touches T)
1:	ldd  r24,Z+SP_SPR
	ldi  ZL,lo8(sprite_art)
	ldi  ZH,hi8(sprite_art)
	lsl  r24
	lsl  r24			;4 bytes an entry(fewer than 64 sprites)
	add  ZL,r24
	adc  ZH,r1
	lpm  XL,Z+
	lpm  XH,Z+
	lpm  r24,Z+
	lpm  r25,Z
	movw ZL,r24
	add  ZL,r18
	adc  ZH,r1
	add  ZL,r18
	adc  ZH,r1
	lpm  r24,Z+			;where the art row starts
	lpm  r25,Z
	movw ZL,XL
	add  ZL,r24
	adc  ZH,r25
	lpm  r6,Z+			;its runs
	clr  r7
	movw r8,r2
	clr  r10
	clr  r12
	ldi  YL,lo8(blk_buf)
	ldi  YH,hi8(blk_buf)

sr_loop:
	tst  r6
	brne 3f
	rjmp sr_done
3:	dec  r6
	lpm  r18,Z+			;colour
	lpm  r19,Z+			;length
	brts sr_body			;a race car: its own colours
sr_run:
	add  r7,r19
	mul  r7,r4			;the run's end: x0 + (art pixels * sx >> 8)
	mov  r20,r1
	clr  r21
	mul  r7,r5
	add  r20,r0
	adc  r21,r1
	clr  r1
	add  r20,r2
	adc  r21,r3
	cpi  r18,TRANSPARENT
	breq sr_clear
	tst  r11
	brne sr_lod
	ldi  r24,MAXO			;opaque: add it to the block
	cp   r10,r24
	brsh sr_next
	rcall clip_xa
	st   Y+,r24
	st   Y+,r18
	inc  r10
	rjmp sr_next
sr_lod:
	tst  r10
	brne 1f
	movw r14,r8			;the first opaque pixel
	inc  r10
1:	movw r16,r20
	cp   r12,r19
	brsh sr_next
	mov  r12,r19			;the widest so far
	mov  r13,r18
	rjmp sr_next
sr_clear:				;a gap: paint the block before it
	tst  r11
	brne sr_next
	tst  r10
	breq sr_next
	rcall clip_xa
	st   Y,r24
	movw r8,r20			;before the call: paint_block uses r18-r27
	push ZL
	push ZH
	ldi  r24,lo8(blk_buf)
	ldi  r25,hi8(blk_buf)
	mov  r22,r10
	rcall paint_block
	pop  ZH
	pop  ZL
	clr  r10
	ldi  YL,lo8(blk_buf)
	ldi  YH,hi8(blk_buf)
	rjmp sr_loop
sr_next:
	movw r8,r20
	rjmp sr_loop
sr_body:				;the placeholders become the car's colours
	cpi  r18,BODY
	brne 1f
	lds  r18,body_col
1:	cpi  r18,BODY_DK
	brne sr_run
	lds  r18,body_dk
	rjmp sr_run

sr_done:
	tst  r10
	breq sr_ret
	tst  r11
	brne sr_done_lod
	rcall clip_xa			;the last block
	st   Y,r24
	rjmp sr_paint
sr_done_lod:
	movw r8,r14
	rcall clip_xa
	sts  blk_buf,r24
	sts  blk_buf+1,r13
	movw r8,r16
	rcall clip_xa
	sts  blk_buf+2,r24
	ldi  r24,1
	mov  r10,r24
sr_paint:
	ldi  r24,lo8(blk_buf)
	ldi  r25,hi8(blk_buf)
	mov  r22,r10
	rcall paint_block
sr_ret:
	ret

sr_pop:
	pop  r29
	pop  r28
	pop  r17
	pop  r16
	pop  r15
	pop  r14
	pop  r13
	pop  r12
	pop  r11
	pop  r10
	pop  r9
	pop  r8
	pop  r7
	pop  r6
	pop  r5
	pop  r4
	pop  r3
	pop  r2
	ret

;r24 = r9:r8 limited to 0..SCREEN_W
clip_xa:
	clr  r24
	sbrc r9,7
	ret
	ldi  r24,SCREEN_W
	cp   r8,r24
	cpc  r9,r1
	brsh 1f
	mov  r24,r8
1:	ret
