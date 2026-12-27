#include <avr/io.h>

.global init_sound
.global process_music
.global update_sound

.global ch0_fade_target, ch1_fade_target
.global ch0_fade_speed, ch1_fade_speed

.equ GPI_CH0   , _SFR_IO_ADDR(GPIOR0)   ; ch0_cur latch
.equ GPI_CH1   , _SFR_IO_ADDR(GPIOR1)   ; ch1_cur latch
.equ GPI_FLG   , _SFR_IO_ADDR(GPIOR2)   ; flags

.equ SPDR_IO  , _SFR_IO_ADDR(SPDR)
.equ OCR2A_IO , _SFR_IO_ADDR(OCR2A)

.equ CS_IO    , _SFR_IO_ADDR(PORTD)
.equ CS_BIT   , 6

.equ SYNC_IO  , _SFR_IO_ADDR(SYNC_PORT)
.equ SYNC_PIN , SYNC_PIN

.equ PHASE_BIT , 0                      ; toggles each scanline
.equ ARM0_BIT  , 2                      ; queued arm for Ch0
.equ ARM1_BIT  , 3                      ; queued arm for Ch1


 .section .bss                 ; uninitialized data → starts as 0
    .p2align 0                    ; byte alignment is fine on AVR

    ; -------- Channel 0 --------
    .global ch0_pos0,   ch0_pos1,   ch0_pos2
    .global ch0_start0, ch0_start1, ch0_start2
    .global ch0_end0,   ch0_end1,   ch0_end2
    .global ch0_next
    .global ch0_vol
    .global ch0_fade_speed, ch0_fade_target

ch0_pos0:        .byte 1          ; 24-bit current position (lo)
ch0_pos1:        .byte 1          ;                              (mi)
ch0_pos2:        .byte 1          ;                              (hi/bank)
ch0_start0:      .byte 1          ; 24-bit loop start (lo)
ch0_start1:      .byte 1          ;                       (mi)
ch0_start2:      .byte 1          ;                       (hi/bank)
ch0_end0:        .byte 1          ; 24-bit loop end (one-past-last) (lo)
ch0_end1:        .byte 1          ;                                (mi)
ch0_end2:        .byte 1          ;                                (hi/bank)
ch0_next:        .byte 1          ; cached “next” sample (fetched last line)
ch0_vol:         .byte 1          ; volume 0..255
ch0_fade_speed:  .byte 1          ; VSYNC fade speed (signed)
ch0_fade_target: .byte 1          ; VSYNC fade target volume

    ; -------- Channel 1 --------
    .global ch1_pos0,   ch1_pos1,   ch1_pos2
    .global ch1_start0, ch1_start1, ch1_start2
    .global ch1_end0,   ch1_end1,   ch1_end2
    .global ch1_next
    .global ch1_vol
    .global ch1_fade_speed, ch1_fade_target

ch1_pos0:        .byte 1
ch1_pos1:        .byte 1
ch1_pos2:        .byte 1
ch1_start0:      .byte 1
ch1_start1:      .byte 1
ch1_start2:      .byte 1
ch1_end0:        .byte 1
ch1_end1:        .byte 1
ch1_end2:        .byte 1
ch1_next:        .byte 1
ch1_vol:         .byte 1
ch1_fade_speed:  .byte 1
ch1_fade_target: .byte 1



.section .text.init_sound
.global init_sound
init_sound:
    ldi   r16, 128
    out   GPI_CH0, r16          ; seed latches to neutral (0x80)
    out   GPI_CH1, r16
    sts   ch0_next, r16
    sts   ch1_next, r16

    clr   r16
    sts   ch0_vol, r16          ; mute both channels
    sts   ch1_vol, r16
    sts   ch0_fade_speed,  r16  ; clear fades
    sts   ch1_fade_speed,  r16
    sts   ch0_fade_target, r16
    sts   ch1_fade_target, r16

    ; PHASE = 0 → first HSYNC fetches Ch0
    in    r16, GPI_FLG
    cbr   r16, (1<<PHASE_BIT)
    out   GPI_FLG, r16
    ret


; ZL on entry = video phase bits: bit0 pre/post-EQ, bit1 HSYNC
; r0/r1 may be clobbered (r1 cleared before ret). Others saved.

/* ---------------------------------------------------------
 * process_music
 *  - Updates Ch0 and Ch1 fades at VSYNC:
 *	speed < 0: vol -= |speed|, clamp to target, stop (speed=0)
 *	speed > 0: vol +=  speed , clamp to target, stop (speed=0)
 *  - Clobbers r16..r20; preserves all others.
 *  - ~60–70 cycles total (tiny).
 * --------------------------------------------------------- */
.section .text.process_music
process_music:
	push  r16
	push  r17
	push  r18
	push  r19
	push  r20

;-------- Channel 0 --------
	lds   r16, ch0_fade_speed
	tst   r16
	breq  .Lch0_done		;no fade armed?

	lds   r17, ch0_vol		;vol
	lds   r18, ch0_fade_target	;target

	sbrs  r16, 7			;sign bit set?(negative speed)
	rjmp  .Lch0_pos

		;---- negative fade: vol -= (-speed) ----
	mov   r19, r16
	neg   r19			;r19 = -speed (magnitude)
	mov   r20, r17			;tmp = vol
	sub   r20, r19			;tmp = vol - mag
	cp	r20, r18
	brlo  .Lch0_clamp		;if tmp < target → clamp to target, stop
	mov   r17, r20			;else write tmp
	rjmp  .Lch0_store

.Lch0_pos:	;---- positive fade: vol += speed ----
	mov   r20, r17			;tmp = vol
	add   r20, r16			;tmp = vol + speed
	cp    r20, r18
	brcc  .Lch0_clamp		;if tmp >= target → clamp to target, stop
	mov   r17, r20			;else write tmp
	rjmp  .Lch0_store

.Lch0_clamp:
	mov   r17, r18			;vol = target
	clr   r16			;stop fade (speed = 0)

.Lch0_store:
	sts   ch0_vol,		r17
	sts   ch0_fade_speed, r16

.Lch0_done:

;-------- Channel 1 --------
	lds   r16, ch1_fade_speed
	tst   r16
	breq  .Lch1_done

	lds   r17, ch1_vol
	lds   r18, ch1_fade_target

	sbrs  r16, 7
	rjmp  .Lch1_pos

	;---- negative fade ----
	mov   r19, r16
	neg   r19
	mov   r20, r17
	sub   r20, r19
	cp    r20, r18
	brlo  .Lch1_clamp
	mov   r17, r20
	rjmp  .Lch1_store

.Lch1_pos:
	;---- positive fade ----
	mov   r20, r17
	add   r20, r16
	cp    r20, r18
	brcc  .Lch1_clamp
	mov   r17, r20
	rjmp  .Lch1_store

.Lch1_clamp:
	mov   r17, r18
	clr   r16

.Lch1_store:
	sts   ch1_vol, r17
	sts   ch1_fade_speed, r16

.Lch1_done:
	pop   r20
	pop   r19
	pop   r18
	pop   r17
	pop   r16
	ret


; On entry: ZL holds video phase flags (bit0 pre/post-EQ, bit1 HSYNC)
; Clobbers: r0/r1 only (ABI-scratch). r1 is cleared before ret.
.section .text.update_sound
update_sound:
	push  r16
	push  r17
	push  r18
	push  r19
	push  r20
	push  r21
	push  r22
	mov   r22, ZL				 ;save video-phase flags (bit0 pre/post-EQ, bit1 HSYNC)
	clr   r1

	;---------- Dispatch by PHASE ----------
	in    r16, GPI_FLG
	sbrs  r16, PHASE_BIT		  ;0 → fetch Ch0, 1 → fetch Ch1
	rjmp  .L_ch0
	rjmp  .L_ch1


;=====================================================================
;  FETCH Ch0 (2 bytes)
;=====================================================================
.L_ch0:
	;consume ARM0 so THIS fetch uses the just-written state
	in    r16, GPI_FLG
	cbr   r16, (1<<ARM0_BIT)	  ;clear ARM0 (one-shot)
	out   GPI_FLG, r16

	;---- CS low ----
	cbi   CS_IO, CS_BIT

	;WRITE #1: CMD 0x03
	ldi   r16, 0x03
	out   SPDR_IO, r16

	;---- GAP#CMD->A2 (≥17): eqmask + A2 ----
	lds   r18, ch0_pos2			;P2
	lds   r19, ch0_pos1			;P1
	lds   r20, ch0_pos0			;P0

	lds   r21, ch0_end2			;eq = (P^E) aggregate
	mov   r0,  r18
	eor   r0,  r21
	lds   r21, ch0_end1
	mov   r17, r19
	eor   r17, r21
	or    r0,  r17
	lds   r21, ch0_end0
	mov   r17, r20
	eor   r17, r21
	or    r0,  r17
	subi  r0,  1
	clr   r21
	sbc   r21, r21				 ;r21 = eqmask (FF if P==E else 00)

	lds   r16, ch0_start2
	mov   r17, r18
	eor   r17, r16
	and   r17, r21
	eor   r18, r17				;A2

	;WRITE #2: A2
	out   SPDR_IO, r18

	;---- GAP#A2->A1 (≥17): compute A1 ----
	lds   r16, ch0_start1
	mov   r17, r19
	eor   r17, r16
	and   r17, r21
	eor   r19, r17				;A1
	nop;nop;nop;nop;nop			;trimmed pad

	;WRITE #3: A1
	out   SPDR_IO, r19

	;---- GAP#A1->A0 (≥17): compute A0 + edge + pos base ----
	lds   r16, ch0_start0
	mov   r17, r20
	eor   r17, r16
	and   r17, r21
	eor   r20, r17				 ;A0

	;pre/post-EQ edge (3-cycle constant slot)
	sbrs  r22, 0
	rjmp  .+2
	sbi   SYNC_IO, SYNC_PIN

	;pos_base := A + 2
	mov   r16, r20				 ;A0
	mov   r17, r19				 ;A1
	mov   r21, r18				 ;A2
	subi  r16, 0xFE
	sbci  r17, 0xFF
	sbci  r21, 0xFF

	;WRITE #4: A0
	out   SPDR_IO, r20

	;---- GAP#A0->D0 (≥17): promote Ch1 (with one-shot suppression if ARM1) ----
	in    r18, GPI_FLG
	sbrs  r18, ARM1_BIT			;ARM1 set? (skip next if set)
	rjmp  1f
	in    r18, GPI_CH1        ; NEW: hold last sample one line (no dead/neutral line);
	rjmp  2f
1:  lds   r18, ch1_next			;normal promote
2:  out   GPI_CH1, r18
	nop;nop;nop;nop				;pad to ensure ≥17 gap overall

	;WRITE #5: 0x00 -> DATA0
	clr   r20
	out   SPDR_IO, r20

	;---- WAIT DATA0 (~16): scale OTHER (Ch1) ----
	in    r18, GPI_CH1			 ;ch1_cur
	lds   r19, ch1_vol
	mov   r20, r19
	mul   r18, r19				 ;r1:r0 = s*vol
	mov   r18, r1				  ;(s*vol)>>8
	lsr   r20					  ;vol>>1
	ldi   r19, 128
	sub   r19, r20				 ;128 - (vol>>1)
	add   r18, r19				 ;scaled OTHER in r18

	;READ DATA0
	in    r20, SPDR_IO			 ;r20 = ch0_now

	;WRITE #6: 0x00 -> DATA1
	clr   r0
	out   SPDR_IO, r0

	;---- WAIT DATA1 (~16): scale FETCHED (Ch0) ----
	lds   r19, ch0_vol
	mov   r0,  r19
	mul   r20, r19
	mov   r20, r1
	lsr   r0
	ldi   r19, 128
	sub   r19, r0
	add   r20, r19				 ;scaled FETCHED in r20

	;READ DATA1
	in	r0,  SPDR_IO			 ;r0 = ch0_next
	sbi   CS_IO, CS_BIT

	;latch now/next for ch0
	out   GPI_CH0, r20
	sts   ch0_next, r0

	;commit ch0_pos := A + 2
	sts   ch0_pos0, r16
	sts   ch0_pos1, r17
	sts   ch0_pos2, r21

	;mix (top-clip): r18 + r20
	add   r20, r18
	clr   r0
	adc   r0,  r0
	neg   r0
	or    r20, r0
	out   OCR2A_IO, r20

	;HSYNC edge (3-cycle slot)
	sbrs  r22, 1
	rjmp  .+2
	sbi   SYNC_IO, SYNC_PIN

	;toggle PHASE
	in    r16, GPI_FLG
	ldi   r17, (1<<PHASE_BIT)
	eor   r16, r17
	out   GPI_FLG, r16

	clr   r1
	pop   r22
	pop   r21
	pop   r20
	pop   r19
	pop   r18
	pop   r17
	pop   r16
	ret


;=====================================================================
;	  FETCH Ch1 (2 bytes)
;=====================================================================
.L_ch1:
	;Consume ARM1 so THIS fetch uses the just-written state
	in    r16, GPI_FLG
	cbr   r16, (1<<ARM1_BIT)	  ;clear ARM1
	out   GPI_FLG, r16

	;---- CS low ----
	cbi   CS_IO, CS_BIT

	;WRITE #1: CMD 0x03
	ldi   r16, 0x03
	out   SPDR_IO, r16

	;---- GAP#CMD->A2 (≥17): eqmask + A2 ----
	lds   r18, ch1_pos2
	lds   r19, ch1_pos1
	lds   r20, ch1_pos0

	lds   r21, ch1_end2
	mov   r0,  r18
	eor   r0,  r21
	lds   r21, ch1_end1
	mov   r17, r19
	eor   r17, r21
	or	r0,  r17
	lds   r21, ch1_end0
	mov   r17, r20
	eor   r17, r21
	or    r0,  r17
	subi  r0,  1
	clr   r21
	sbc   r21, r21				 ;eqmask

	lds   r16, ch1_start2
	mov   r17, r18
	eor   r17, r16
	and   r17, r21
	eor   r18, r17				 ;A2

	;WRITE #2: A2
	out   SPDR_IO, r18

	;---- GAP#A2->A1 (≥17): compute A1 ----
	lds   r16, ch1_start1
	mov   r17, r19
	eor   r17, r16
	and   r17, r21
	eor   r19, r17				 ;A1
	nop;nop;nop;nop;nop			;trimmed pad

	;WRITE #3: A1
	out   SPDR_IO, r19

	;---- GAP#A1->A0 (≥17): compute A0 + edge + pos base ----
	lds   r16, ch1_start0
	mov   r17, r20
	eor   r17, r16
	and   r17, r21
	eor   r20, r17				 ;A0

	sbrs  r22, 0
	rjmp  .+2
	sbi   SYNC_IO, SYNC_PIN

	mov   r16, r20
	mov   r17, r19
	mov   r21, r18
	subi  r16, 0xFE
	sbci  r17, 0xFF
	sbci  r21, 0xFF

	;WRITE #4: A0
	out   SPDR_IO, r20

	;---- GAP#A0->D0 (≥17): promote Ch0 (with one-shot suppression if ARM0) ----
	in    r18, GPI_FLG
	sbrs  r18, ARM0_BIT
	rjmp  3f
	in    r18, GPI_CH0     ; NEW: hold last sample one line
	rjmp  4f
3:  lds   r18, ch0_next
4:  out   GPI_CH0, r18
	nop;nop;nop;nop				;pad to ensure ≥17 gap overall

	;WRITE #5: 0x00 -> DATA0
	clr   r20
	out   SPDR_IO, r20

	;---- WAIT DATA0 (~16): scale OTHER (Ch0) ----
	in    r18, GPI_CH0
	lds   r19, ch0_vol
	mov   r20, r19
	mul   r18, r19
	mov   r18, r1
	lsr   r20
	ldi   r19, 128
	sub   r19, r20
	add   r18, r19

	;READ DATA0
	in    r20, SPDR_IO			 ;ch1_now

	;WRITE #6: 0x00 -> DATA1
	clr   r0
	out   SPDR_IO, r0

	;---- WAIT DATA1 (~16): scale FETCHED (Ch1) ----
	lds   r19, ch1_vol
	mov   r0,  r19
	mul   r20, r19
	mov   r20, r1
	lsr   r0
	ldi   r19, 128
	sub   r19, r0
	add   r20, r19

	;READ DATA1
	in    r0,  SPDR_IO 				;ch1_next
	sbi   CS_IO, CS_BIT

	;Latch now/next for ch1
	out   GPI_CH1, r20
	sts   ch1_next, r0

	;Commit ch1_pos := A + 2
	sts   ch1_pos0, r16
	sts   ch1_pos1, r17
	sts   ch1_pos2, r21

	;Mix (top-clip): r18 + r20
	add   r20, r18
	clr   r0
	adc   r0,  r0
	neg   r0
	or    r20, r0
	out   OCR2A_IO, r20

	sbrs  r22, 1
	rjmp  .+2
	sbi   SYNC_IO, SYNC_PIN			;HSYNC edge

	in    r16, GPI_FLG
	ldi   r17, (1<<PHASE_BIT)
	eor   r16, r17				;toggle phase
	out   GPI_FLG, r16

	clr   r1
	pop   r22
	pop   r21
	pop   r20
	pop   r19
	pop   r18
	pop   r17
	pop   r16
	ret


/* -----------------------------------------------------------
 * void OncePCM(uint8_t pos_bank, uint16_t pos_addr,
 *              uint8_t end_bank, uint16_t end_addr,
 *              uint8_t chan, uint8_t vol)
 *
 * ABI (AVR-GCC):
 *   r24 = pos_bank
 *   r23:r22 = pos_addr  (low in r22)
 *   r20 = end_bank
 *   r19:r18 = end_addr  (low in r18)
 *   r16 = chan (0/1)    [call-saved, read-only]
 *   r14 = vol           [call-saved, read-only]
 *
 * Behavior:
 *   start := end
 *   end   := end + 2
 *   pos   := pos
 *   vol   := vol
 *   ARMx  := 1 (queue start; ISR consumes at fetch and suppresses stale promote)
 * ----------------------------------------------------------- */
.section .text.OncePCM
OncePCM:
    ; Compute end+2 in r18:r19:r20
    ldi   r21, 2
    add   r18, r21
    adc   r19, r1
    adc   r20, r1

    tst   r16
    breq  .Lonce_ch0

    ; ---------- CH1 ----------
    ; start = (end+2) - 2  → original end
    subi  r18, 2
    sbci  r19, 0
    sbci  r20, 0
    sts   ch1_start0, r18
    sts   ch1_start1, r19
    sts   ch1_start2, r20
    ; end = end+2 (add 2 back)
    subi  r18, -2
    sbci  r19, -0
    sbci  r20, -0
    sts   ch1_end0,   r18
    sts   ch1_end1,   r19
    sts   ch1_end2,   r20
    ; pos = pos
    sts   ch1_pos0,   r22
    sts   ch1_pos1,   r23
    sts   ch1_pos2,   r24
    ; vol
    mov   r18, r14
    sts   ch1_vol,    r18
    ; ARM1 = 1
    in    r0,  _SFR_IO_ADDR(GPIOR2)
    ori   r0,  (1<<3)                ; ARM1 bit
    out   _SFR_IO_ADDR(GPIOR2), r0
    ret

.Lonce_ch0:
    ; ---------- CH0 ----------
    ; start = (end+2) - 2  → original end
    subi  r18, 2
    sbci  r19, 0
    sbci  r20, 0
    sts   ch0_start0, r18
    sts   ch0_start1, r19
    sts   ch0_start2, r20
    ; end = end+2 (add 2 back)
    subi  r18, -2
    sbci  r19, -0
    sbci  r20, -0
    sts   ch0_end0,   r18
    sts   ch0_end1,   r19
    sts   ch0_end2,   r20
    ; pos = pos
    sts   ch0_pos0,   r22
    sts   ch0_pos1,   r23
    sts   ch0_pos2,   r24
    ; vol
    mov   r18, r14
    sts   ch0_vol,    r18
    ; ARM0 = 1
    in    r0,  _SFR_IO_ADDR(GPIOR2)
    ori   r0,  (1<<2)                ; ARM0 bit
    out   _SFR_IO_ADDR(GPIOR2), r0
    ret


/* -----------------------------------------------------------
 * void LoopPCM(uint8_t pos_bank,   uint16_t pos_addr,
 *              uint8_t start_bank, uint16_t start_addr,
 *              uint8_t end_bank,   uint16_t end_addr,
 *              uint8_t chan, uint8_t vol)
 *
 * ABI (AVR-GCC):
 *   r24 = pos_bank
 *   r23:r22 = pos_addr
 *   r20 = start_bank
 *   r19:r18 = start_addr
 *   r16 = end_bank
 *   r15:r14 = end_addr
 *   r12 = chan (0/1)     [call-saved, read-only]
 *   r10 = vol            [call-saved, read-only]
 *
 * Behavior:
 *   start := start
 *   end   := end
 *   pos   := pos
 *   vol   := vol
 *   ARMx  := 1
 * ----------------------------------------------------------- */
.section .text.LoopPCM
LoopPCM:
    tst   r12
    breq  .Lloop_ch0

    ; ---------- CH1 ----------
    ; start
    sts   ch1_start0, r18
    sts   ch1_start1, r19
    sts   ch1_start2, r20
    ; end
    sts   ch1_end0,   r14
    sts   ch1_end1,   r15
    sts   ch1_end2,   r16
    ; pos
    sts   ch1_pos0,   r22
    sts   ch1_pos1,   r23
    sts   ch1_pos2,   r24
    ; vol
    mov   r18, r10
    sts   ch1_vol,    r18
    ; ARM1 = 1
    in    r0,  _SFR_IO_ADDR(GPIOR2)
    ori   r0,  (1<<3)
    out   _SFR_IO_ADDR(GPIOR2), r0
    ret

.Lloop_ch0:
    ; ---------- CH0 ----------
    ; start
    sts   ch0_start0, r18
    sts   ch0_start1, r19
    sts   ch0_start2, r20
    ; end
    sts   ch0_end0,   r14
    sts   ch0_end1,   r15
    sts   ch0_end2,   r16
    ; pos
    sts   ch0_pos0,   r22
    sts   ch0_pos1,   r23
    sts   ch0_pos2,   r24
    ; vol
    mov   r18, r10
    sts   ch0_vol,    r18
    ; ARM0 = 1
    in    r0,  _SFR_IO_ADDR(GPIOR2)
    ori   r0,  (1<<2)
    out   _SFR_IO_ADDR(GPIOR2), r0
    ret