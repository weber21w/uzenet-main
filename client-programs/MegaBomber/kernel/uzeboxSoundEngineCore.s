/*
 *  Uzebox Kernel
 *  Copyright (C) 2008-2009 Alec Bourque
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

#include <avr/io.h>
#include <defines.h>
#ifdef MB_BELL_PITCH_CURVES
#include "midi_bell_pitch.s.inc"
#endif
#if defined(MEGABOMBER_BASE_PARENT) && !defined(MEGABOMBER_INTRO)
#include "midi_pause_pitch.s.inc"
#endif
#ifdef MEGABOMBER_BASE_PARENT
#include "midi_menu_tone.s.inc"
#ifdef MB_RESIDENT_MIDI
#include "midi_note_start.s.inc"
#endif
#endif

.global update_sound
.global update_sound_buffer_2
.global MixSound
.global SetMixerNote
.global SetMixerVolume
.global SetMixerWave
.global SetMixerNoiseParams
.global waves
.global tr4_barrel_lo
.global tr4_barrel_hi
.global tr4_params

#if MIDI_IN == ENABLED
//.global midi_rx_buf_start
//.global midi_rx_buf_end
//.global midi_rx_buf
#endif


//Public variables
.global mixer



#define vol 			0
#define step_lo			1
#define step_hi			2
#define samplepos_frac	3
#define samplepos_lo	4
#define samplepos_hi	5

.section .bss

; Inline mixer: 6 bytes/channel, no 524-byte VSYNC ring buffer.
mixer:
mixerStruct:
; GCC14-PORT (upstream candidate): binutils >= 2.38 rejects data values in .bss
;   ("attempt to store non-zero value in section .bss"). Old gas silently
;   reserved one byte per '.byte N' / two per '.word N' and discarded N, so
;   '.space 1' / '.space 2' below give an identical RAM layout on old and new
;   toolchains.
tr1_vol:       .space 1
tr1_step_lo:   .space 1
tr1_step_hi:   .space 1
tr1_pos_frac:  .space 1
tr1_pos_lo:    .space 1
tr1_pos_hi:    .space 1

tr2_vol:       .space 1
tr2_step_lo:   .space 1
tr2_step_hi:   .space 1
tr2_pos_frac:  .space 1
tr2_pos_lo:    .space 1
tr2_pos_hi:    .space 1

tr3_vol:       .space 1
tr3_step_lo:   .space 1
tr3_step_hi:   .space 1
tr3_pos_frac:  .space 1
tr3_pos_lo:    .space 1
tr3_pos_hi:    .space 1

tr4_vol:       .space 1
tr4_params:    .space 1
tr4_barrel_lo: .space 1
tr4_barrel_hi: .space 1
tr4_divider:   .space 1
tr4_reserved1: .space 1
#if SOUND_CHANNEL_5_ENABLE
tr5_vol:       .space 1
tr5_step_lo:   .space 1
tr5_step_hi:   .space 1
tr5_pos_frac:  .space 1
tr5_pos_lo:    .space 1
tr5_pos_hi:    .space 1
#endif

.section .text
	



;**********************
; SET NOTE
;(C-call compatible)
; r24: Channel (0,1,2,3)
; r22: -MIDI note, 69=A5(440) for waves channels (0,1,2)
;      -Noise params for channel 3
;***********************
SetMixerNote:
	clr r25
	clr r23

#if MIXER_CHAN4_TYPE == 0
	cpi r24,3
#if SOUND_CHANNEL_5_ENABLE
	brne set_note_waves
#else
	brlo set_note_waves
#endif
	ret
#endif

set_note_waves:
	;get step for note
	ldi ZL,lo8(steptable)
	ldi ZH,hi8(steptable)
	lsl r22
	rol r23
	add ZL,r22
	adc ZH,r23	

	lpm r26,Z+
	lpm r27,Z

	ldi ZL,lo8(mixerStruct)
	ldi ZH,hi8(mixerStruct)
	ldi r18,CHANNEL_STRUCT_SIZE
	mul r18,r24
	add ZL,r0
	adc ZH,r1

	std Z+step_lo,r26
	std Z+step_hi,r27

	clr r1
	

	ret

#if MIXER_CHAN4_TYPE == 0
;**********************
; SET NOISE CHANNEL PARAMS
;(C-call compatible)
; r24: noise divider
;*****************
SetMixerNoiseParams:
	;preserve wave type (7/15 bit)
	lds r25,tr4_params
	andi r25,1
	lsl r24
	or r24,r25

	sts tr4_params,r24	
	ret

#endif

;**********************
; SET sound patch for channel 
; (C-call compatible)
; r24 channel (0,1,2)
; r23:r22 Waves channels: patch (0x00-0xfd) 
;         Noise channel: 0xfe=7 bit lfsr, 0xff=15 bit lfsr
;                 
;***********************
SetMixerWave:
	clr r25
	clr r23

	ldi ZL,lo8(mixerStruct)
	ldi ZH,hi8(mixerStruct)
	ldi r18,CHANNEL_STRUCT_SIZE
	mul r18,r24	
	add ZL,r0
	adc ZH,r1

#if MIXER_CHAN4_TYPE == 0
	cpi r22,0xfe	;7bit lfsr
	brne smw1
	lds r22,tr4_params
	andi r22,0xfe;
	sts tr4_params,r22
	rjmp esmw	
smw1:
	cpi r22,0xff	;15bit lfsr
	brne smw2
	lds r22,tr4_params
	ori r22,0xfe;
	sts tr4_params,r22	
	rjmp esmw
smw2:
#endif

	ldi r23,hi8(waves)
	add r23,r22
	std Z+samplepos_hi,r23 ;store path No

esmw:
	clr r1	
	ret




;**********************
; SET Volume
; (C-call compatible)
; r24 channel (0,1,2,3)
; r22 volume (0x00-0xff)
;***********************
SetMixerVolume:
	clr r25
	clr r23

	ldi ZL,lo8(mixerStruct)
	ldi ZH,hi8(mixerStruct)
	ldi r18,CHANNEL_STRUCT_SIZE
	mul r18,r24	
	add ZL,r0
	adc ZH,r1
	std Z+vol,r22 ;store vol

	clr r1	
	ret


;**********************
; Process music/envelopes once per VSYNC. Audio samples themselves are mixed
; inline during HSYNC by update_sound.
;***********************
#ifdef MB_RESIDENT_MIDI
.section .mbresident.midi,"ax",@progbits
#endif
MixSound:
#if ENABLE_MIXER==1
	call ProcessMusic
#endif
	ret

;****************************
; Inline sound mixing
; In: ZL = video phase (1 = Pre/Post EQ, 2 = HSync, 0/4 = no sync raise)
; Both four- and five-voice paths preserve the same sync SBI locations.
; Destroys: Z, r0, r1
;****************************
update_sound:
	push  r18
	push  r17
	push  r16

	mov   r18, ZL

	; Channel 1
	lds   r17, tr1_pos_frac
	lds   ZL,  tr1_pos_lo
	lds   ZH,  tr1_pos_hi
	lds   r16, tr1_step_lo
	add   r17, r16
	lds   r16, tr1_step_hi
	adc   ZL,  r16
	lpm   r16, Z
	sts   tr1_pos_lo, ZL
	sts   tr1_pos_frac, r17
	lds   r17, tr1_vol
	mulsu r16, r17
	sbc   r0, r0

	; Channel 2
	lds   r17, tr2_pos_frac
	lds   ZL,  tr2_pos_lo
	lds   ZH,  tr2_pos_hi
	lds   r16, tr2_step_lo
	add   r17, r16
	lds   r16, tr2_step_hi
	adc   ZL,  r16
	lpm   r16, Z
	sts   tr2_pos_lo, ZL
	sts   tr2_pos_frac, r17
	movw  ZL, r0
	lds   r17, tr2_vol
	mulsu r16, r17
	sbc   r0, r0
	add   r1, ZH
	lds   r17, tr3_pos_frac

	; 68-cycle PRE/POST-EQ sync edge
	sbrc  r18, 0
	sbi   _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN

	adc   r0, ZL

	; Channel 3
	lds   ZL,  tr3_pos_lo
	lds   ZH,  tr3_pos_hi
	lds   r16, tr3_step_lo
	add   r17, r16
	lds   r16, tr3_step_hi
	adc   ZL,  r16
	lpm   r16, Z
	sts   tr3_pos_lo, ZL
	sts   tr3_pos_frac, r17
	movw  ZL, r0
	lds   r17, tr3_vol
	mulsu r16, r17
	sbc   r0, r0
	add   r1, ZH
	adc   r0, ZL

	; Channel 4: 7/15-bit LFSR noise
	lds   r16, tr4_barrel_lo
	lds   r17, tr4_barrel_hi
	lds   ZH,  tr4_vol
	lsr   ZH
	clc
	sbrc  r16, 0
	neg   ZH
	sbc   ZL, ZL
	add   r1, ZH
	adc   r0, ZL
	lds   ZL, tr4_divider
	subi  ZL, 2
	brcs  ch4_shift_inline
	; Three-cycle delays must preserve ZL: it is the decremented noise timer.
	; ZH is dead until MOVW below. Reading into ZL made the timer depend on
	; whatever game-code bytes happened to be at Z, changing noise per map.
	lpm   ZH, Z
	lpm   ZH, Z
	lpm   ZH, Z
	rjmp  ch4_end_inline
ch4_shift_inline:
	mov   ZL, r16
	lsr   r17
	ror   r16
	eor   ZL, r16
	bst   ZL, 0
	bld   r17, 6
	lds   ZL, tr4_params
	sbrs  ZL, 0
	bld   r16, 6
ch4_end_inline:
	sts   tr4_barrel_lo, r16
	sts   tr4_barrel_hi, r17
	sts   tr4_divider, ZL

	movw  ZL, r0
#if SOUND_CHANNEL_5_ENABLE
	; Keep the HSYNC edge fixed while deferring register restoration.
	nop
	nop
	nop
	nop
#else
	pop   r16
	pop   r17
#endif

	; 136-cycle HSYNC edge, including the caller's fixed entry overhead
	sbrc  r18, 1
	sbi   _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN

#if SOUND_CHANNEL_5_ENABLE
	; Fifth fixed-wave voice: supporting music, preempted by tonal effects.
	; This runs after the
	; existing sync edge and adds 32 cycles to the scanline mixer return.
	lds   r17, tr5_pos_frac
	lds   ZL,  tr5_pos_lo
	lds   ZH,  tr5_pos_hi
	lds   r16, tr5_step_lo
	add   r17, r16
	lds   r16, tr5_step_hi
	adc   ZL,  r16
	lpm   r16, Z
	sts   tr5_pos_lo, ZL
	sts   tr5_pos_frac, r17
	movw  ZL, r0
	lds   r17, tr5_vol
	mulsu r16, r17
	sbc   r0, r0
	add   r1, ZH
	adc   r0, ZL
	movw  ZL, r0
	pop   r16
	pop   r17
#endif

	; Convert signed mix to unsigned and saturate.
	subi  ZH, 0x80
	sbci  ZL, 0xFF
	brpl  .+6
	ldi   ZH, 0x00
	nop
	rjmp  .+6
	cpi   ZL, 0x00
	breq  .+2
	ldi   ZH, 0xFF
	sts   _SFR_MEM_ADDR(OCR2A), ZH

#if MB_NET_TEST
	push r16
	push r17
	rcall mb_uart_rx
	rcall mb_uart_tx
	pop r17
	pop r16
#endif

	pop   r18
	ret

;***************************************************************************
; Timing-only replacement for the buffered mixer's update_sound_buffer_2.
;
; The legacy video core calls this during PRE-EQ / EQ / POST-EQ.  With the
; inline mixer we do not need another sample on those half-lines, but the
; call must consume the same time or vertical sync pulse widths are wrong.
;
; 1 (LDI) + 56 (19-iteration DEC/BRNE) + 1 (NOP) + 4 (RET) = 62 cycles.
; CALL from the video core adds 4 cycles, for the original 66-cycle slot.
; Destroys: ZL
;***************************************************************************
update_sound_buffer_2:
#if MB_NET_TEST
	push r0
	push r18
	push ZH
	rcall mb_uart_rx
	pop ZH
	pop r18
	pop r0
	.rept 20
	nop
	.endr
#else
	ldi   ZL, 19
1:	dec   ZL
	brne  1b
	nop
#endif
	ret

#if MB_NET_TEST
#include "midi_uart.inc"
#endif

.section .text
.global steptable
steptable:
#include "data/steptable.inc"
#if MB_DRUM_ASM
/* Music drum commands occupy otherwise-unused padding before the wave bank. */
#include "../data/music/percussion_patches.inc"
#endif

.align 8
waves:
#if INCLUDE_DEFAULT_WAVES == 1
#ifdef MEGABOMBER_BASE_PARENT
    #include "../data/midi_waves.inc"
#else
	#include MIXER_WAVES
#endif
#endif


