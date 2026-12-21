#include <avr/io.h>
#include <defines.h>

/* Uncomment to write OCR2A earlier on non-HSYNC lines */
// #define EARLY_AUDIO_ON_NONSYNC

.global sound_enabled
.global sound_volume
.global sample_pos_lo
.global sample_pos_hi
.global sample_length
.global update_sound

.section .bss

	sound_enabled:			.space 1
	sound_volume:			.space 1
	sample_pos_frac:		.space 1	  ; 24.8 fractional byte
	sample_pos_lo:			.space 1
	sample_pos_mid:			.space 1
	sample_pos_hi:			.space 1
	sample_step_frac:		.space 1	  ; 8.8 step: frac
	sample_step_int:		.space 1	  ; 8.8 step: int (0..255)
	sample_end_lo:			.space 1	  ; loop end (exclusive), 24-bit
	sample_end_mid:			.space 1
	sample_end_hi:			.space 1
	sample_loop_len_lo:		.space 1	  ; loop length, 24-bit; 0 => no loop
	sample_loop_len_mid:	.space 1
	sample_loop_len_hi:		.space 1

.section .text

delay20:
	nop
delay19:
	nop
delay 18:
	nop
delay17:
	nop
delay16:
	nop
delay15:
	lpm
delay12:
	lpm
delay9:
	nop
delay8:
	nop
delay7:
	ret

;****************************
; Inline sound mixing
; In: ZL = video phase (1 = Pre/Post-eq), 2 = Hsync, 0 = No sync
; NOTE: Only HSYNC calls must meet the hard cycle budget for video.
; This may clobber: Z, r0, r1. All other regs are preserved.
;****************************

update_sound:
	
	push  r18											;(2)

	ldd   r18,	 sound_enabled							;(4)
	sbrc  r18, 0										;(5/6)
	rjmp  do_sound1										;(7)
skip_sound1:
	rcall delay19										;(25)
	rjmp  do_uart1										;(27)

do_sound1:
	cbi   SR_PORT, SR_PIN			;select SPI RAM		;(8)
	ldi   r18,	 0x03			  ;read command			;(9)
	out   SR_DR,   r18			   ;send command		;(10)
			ldd   r18,	 sound_enabled					;(11)
			push  r26									;(13)
			push  r25									;(15)
			push  r24									;(17)
			ld	r24,	 mix_pos_lo						;(19)
			ld	r25,	 mix_pos_mid					;(21)
			ld	r26,	 mix_pos_hi						;(23)
			lpm											;(26)

	out   SR_DR,   r26		;address bits 23..16 		;(27)

do_uart1:												;(27)
#if (UART == 0)
			rcall delay20								;(47)
#else
			; UART RX service (fits in this SPI gap)
			ldi   ZL,	  lo8(uart_rx_buf)				;(28)
			ldi   ZH,	  hi8(uart_rx_buf)				;(29)
			lds   r19,	 uart_rx_head					;(31)
			eor   r1, r1   ; r1=0						;(32)
			add   ZL,	  r18							;(33)
			adc   ZH,	  r1							;(34)
			inc   r19									;(35)
			andi  r19,	 (UART_RX_BUFFER_SIZE - 1)		;(36)
			lds   r0,	  _SFR_MEM_ADDR(UCSR0A)			;(38)
			sbrc  r0,	  RXC0							;(39/40)
			rjmp  uart_rx_in							;(41)
			rjmp  .										;(42)
			rjmp  .										;(44)
			nop											;(45)
			rjmp  uart_rx_end							;(47)
uart_rx_in:
			lds   r0,	  _SFR_MEM_ADDR(UDR0)			;(43)
			st	Z,	   r0								;(45)
			sts   uart_rx_head, r19						;(47)
#endif
uart_rx_end:											;(47)

	sbrc  r18, 0										;(48/49)
	rjmp  do_sound2										;(50)

skip_sound2:
	rjmp do_uart2										;(51)										

do_sound2:												;(50)
	out   SR_DR,   r25		;address bits 15..8			;(51)

do_uart2:												;(51)
#if (UART == 0)
	rjmp .
	rjmp .
	rjmp .
#else
			;UART TX service
			ldi   ZL,	  lo8(uart_tx_buf)				;(52)
			ldi   ZH,	  hi8(uart_tx_buf)				;(53)
			lds   r19,	 uart_tx_tail					;(55)
			add   ZL,	  r19							;(56)
			adc   ZH,	  r1							;(57)  ; r1 is dontcare here
#endif

;--- Video sync update (LOW pulse for 68 cycles) ---
sbrc  ZL,	 0											;(58/59)
sbi   _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN ;(61)			;(59)
;--------------------------------------------

#if (UART == 0)
			rcall delay17								;(76)
#else
			lds   r0,	  _SFR_MEM_ADDR(UCSR0A)			;(78)
			lds   r1,	  uart_tx_head					;(80)
			cp	r1,	  r19								;(81)
			sbrs  r0,	  UDRE0							;(82/83)
			rjmp  uart_tx_wt							;(84)
			brne  uart_tx_out							;(85/86)
uart_tx_wt:
			rcall delay7								;(92)
			rjmp  uart_tx_end							;(94)
uart_tx_out:
			ld	r0,	  Z									;(88)
			sts   _SFR_MEM_ADDR(UDR0), r0				;(90)
			inc   r19									;(91)
			andi  r19,	 (UART_TX_BUFFER_SIZE - 1)		;(92)
			sts   uart_tx_tail, r19						;(94)
#endif
uart_tx_end:											;(94)

	sbrc  r18, 0										;(95/96)
	rjmp  do_sound3										;(97)

skip_sound3:											;(96)
	rcall delay20										;(116)
	rcall delay9										;(125)
	rjmp  sound_done3									;(127)

do_sound3:												;(97)
	out   SR_DR,   r24			;address bits 7..0;		;(98)

	; ---- 24.8 add: pos += step ----
	lds	 r0,  sample_step_frac							;(100)
	lds	 r1,  sample_step_int							;(102)
	lds	 r23, sample_pos_frac							;(104)
	add	 r23, r0										;(105)
	add	 r24, r1										;(106)
	eor	 r1,  r1					;r1 := 0			;(107)
	adc	 r25, r1										;(108)
	adc	 r26, r1										;(109)

	ldi	 r18, 0xFF										;(110)
	rcall   delay18										;(122)

sound_done3:
;--- Video sync update (136 cy LOW pulse) ---
sbrc  ZL,	 1											;(127)
sbi   _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN					;(128)
;--------------------------------------------

	sbrc  r18, 0										;(129/130)
	rjmp  do_sound4										;(131)

skip_sound4:											;(130)
	ldi   r18, 0										;(131)
	rcall delay20								
	rcall delay20
	ldi   ZH, 0x80
	rjmp  sound_done4

do_sound4:
	out   SR_DR,   r18			;dummy for the read		;(132)

	; -------- wrap/disable + store (fixed-time) ------------
	; Uses r0/r1 scratch; preserves all other borrowed regs.
	push  r12											;(134)
	push  r13											;(136)
	push  r14											;(138)
	push  r16											;(140)
	push  r17											;(142)
	push  r22											;(144)
	push  r23											;(146)

	; load loop end & length (24-bit each)
	lds   r16, sample_end_lo		  ; 2
	lds   r17, sample_end_mid		 ; 2
	lds   r22, sample_end_hi		  ; 2
	lds   r12, sample_loop_len_lo	 ; 2
	lds   r13, sample_loop_len_mid	; 2
	lds   r14, sample_loop_len_hi	 ; 2

	; if (pos_int >= end) { len==0 ? disable : pos_int -= len; }  (fixed-time)
	cp	r24, r16					; 1
	cpc   r25, r17					; 1
	cpc   r26, r22					; 1
	brcc  1f						  ; 2 if wrap, 1 if no-wrap

0:  ; NO-WRAP: pad to match wrap/disable work
	rcall delay10					 ; 10
	nop							   ; +1
	rjmp  2f						  ; +2

1:  ; WRAP/DISABLE
	; --- non-destructive len==0 test using r1 ---
	mov   r1,  r12					; 1
	or	r1,  r13					; 1
	or	r1,  r14					; 1
	breq  3f						  ; 2 if taken, 1 if not

	; len != 0 : subtract once (assumes step_int < loop_len for loops)
	sub   r24, r12					; 1
	sbc   r25, r13					; 1
	sbc   r26, r14					; 1
	nop							   ; 1  pad
	nop							   ; 1  pad
	nop							   ; 1  pad
	rjmp  2f						  ; 2

3:  ; len == 0 : disable (clear bit0 of sound_enabled)
	lds   r0,  sound_enabled		  ; 2
	andi  r0,  0xFE				   ; 1
	sts   sound_enabled, r0		   ; 2
	rjmp  2f						  ; 2

2:  ; store updated position (int + frac)
	sts   sample_pos_lo,   r24		; 2
	sts   sample_pos_mid,  r25		; 2
	sts   sample_pos_hi,   r26		; 2
	sts   sample_pos_frac, r23		; 2

	pop   r23
	pop   r22
	pop   r17
	pop   r16
	pop   r14
	pop   r13
	pop   r12

	in	r18, SR_DR				 ; read sample
	sbi   SR_PORT, SR_PIN			; deselect SPI RAM

	; ---- Mix to 8-bit unsigned (center=0x80) ----
	movw  ZL,	  r0
	lds   r19,	 tr5_vol
	mulsu r18,	 r19				; signed*unsigned → r1:r0
	sbc   r0,	  r0				 ; sign extend into ZH:ZL next
	movw  ZL,	  r0				 ; move to Z for final shaping

	; Final shaping / saturation to [0,255]
	subi  ZH,	  0x80
	sbci  ZL,	  0xFF			   ; bias to unsigned
	brpl  .+6
	ldi   ZH,	  0x00			   ; floor
	nop
	rjmp  .+6
	cpi   ZL,	  0x00
	breq  .+2
	ldi   ZH,	  0xFF			   ; ceiling

#ifdef EARLY_AUDIO_ON_NONSYNC
	; If NOT HSYNC (ZL bit1 = 0), write OCR2A now and return.
	; HSYNC lines fall through to the original write point.
	sbrs  ZL, 1				; skip next if HSYNC (bit set)
	rjmp  early_audio_return   ; non-HSYNC → early out
#endif

	pop   r24
	pop   r25
	pop   r26

sound_done4:
	sts   _SFR_MEM_ADDR(OCR2A), ZH	; Output sound byte (HSYNC path or default)

	pop   r18
	ret

#ifdef EARLY_AUDIO_ON_NONSYNC
early_audio_return:
	sts   _SFR_MEM_ADDR(OCR2A), ZH	; Output sound byte earlier (non-HSYNC)
	pop   r24
	pop   r25
	pop   r26
	pop   r18
	ret
#endif