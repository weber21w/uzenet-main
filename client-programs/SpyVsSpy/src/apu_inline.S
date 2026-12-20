/* SPDX-License-Identifier: GPL-3.0-or-later
 * Four-voice output stage adapted from SMB3/Zelda 2a03_inline.s.
 * Archived original SHA-256: 1cd11cec774bf711cf4d329516a412588640ab1b5947fa5f736a2bab17aec9c1.
 * The oscillator instructions retain that source's behavior; absolute state
 * accesses become caller-owned Y-relative fields and PCM interleave is removed.
 * No source sound-driver, counter or frequency conversion is replaced here.
 * Inherited triangle/noise/linear-mix approximations still need original-game
 * waveform qualification. This module alone is not audible game integration.
 *
 * sample/output: r25:r24=24-byte context, r24=next sample; preserve r1-r23/Y/X.
 * Clobber r0/r24/Z/flags. r25 is retained. sample touches no I/O; output writes
 * the previous sample to OCR2A, then generates the next sample like upstream.
 * Neither entry touches SPI, GPIO sync, SD, or program flash.
 * reset: same context argument, r24=0; preserve r1-r23/Y, clobber X/Z/r25/flags.
 * Caller supplies controls and sample cadence; r1 must be zero on entry.
 */
#include <avr/io.h>
#include "apu_inline.h"
.macro SPY_MIX_WAIT count
    .rept \count
    nop
    .endr
.endm
.macro SPY_TONAL
	ldi  ZL, 0x80

	/* Pulse 1: phase += step, output amp while phase < duty_limit. */
	ldd ZH,Y+0
	ldd r0,Y+2
	add  ZH, r0
	std Y+0,ZH
	ldd ZH,Y+1
	ldd r0,Y+3
	adc  ZH, r0
	std Y+1,ZH
	ldd r0,Y+5
	cp   ZH, r0
	clr  r0
	sbc  r0, r0
	ldd ZH,Y+4
	and  ZH, r0
	add  ZL, ZH

	/* Pulse 2: same oscillator, with its own duty threshold. */
	ldd ZH,Y+6
	ldd r0,Y+8
	add  ZH, r0
	std Y+6,ZH
	ldd ZH,Y+7
	ldd r0,Y+9
	adc  ZH, r0
	std Y+7,ZH
	ldd r0,Y+11
	cp   ZH, r0
	clr  r0
	sbc  r0, r0
	ldd ZH,Y+10
	and  ZH, r0
	add  ZL, ZH

	/* Triangle approximation, fixed-cycle.
	 *
	 * Do not branch on ApuTriAmp here.  Branching on whether triangle is
	 * currently audible moves the SYNC raise point and makes HSYNC pulse with
	 * the music.  Always advance/fold the phase, then mask the signed triangle
	 * offset to zero when the frame-side gate says the channel is silent.
	 */
	ldd ZH,Y+12
	ldd r0,Y+14
	add  ZH, r0
	std Y+12,ZH
	ldd ZH,Y+13
	ldd r0,Y+15
	adc  ZH, r0
	std Y+13,ZH
    ldd ZH,Y+13
	sbrc ZH, 7
	com  ZH
	swap ZH
	andi ZH, 0x0f
	subi ZH, 0x08
	ldd r0,Y+16
	neg  r0
	sbc  r0, r0
	and  ZH, r0
	add  ZL, ZH

.endm
.macro SPY_NOISE
		/* 15-bit NES-style noise, fixed-cycle after the HSYNC rising edge.
		 *
		 * This replaces the old 8-bit Galois shortcut.  The LFSR is stored as a
		 * 15-bit right-shifting value in ApuNoiseLfsr.  On each divider expiry:
		 *
		 *   feedback = bit0 XOR (mode ? bit6 : bit1)
		 *   lfsr >>= 1
		 *   bit14 = feedback
		 *
		 * Only r0/Z are used; do not use r18+ here unless the kernel wrapper is
		 * proven to save them for this custom SOUND_MIXER=3 path.  The no-clock
		 * path burns the same number of cycles as the clock path, so noise period
		 * changes do not make HSYNC pulse with the audio.
		 */
		ldd ZH,Y+21
		dec  ZH
		breq 4f
		std Y+21,ZH
		ldd r0,Y+18
		SPY_MIX_WAIT 24
		rjmp 5f
	4:
		ldd ZH,Y+22
		std Y+21,ZH
		ldd r0,Y+18

		/* Select bit1 or bit6 feedback tap.  Both tap paths are cycle-balanced. */
		ldd ZH,Y+20
		tst  ZH
		brne 6f
		mov  ZH, r0
		lsr  ZH
		eor  ZH, r0
		SPY_MIX_WAIT 4
		bst  ZH, 0
		rjmp 7f
	6:
		mov  ZH, r0
		lsr  ZH
		lsr  ZH
		lsr  ZH
		lsr  ZH
		lsr  ZH
		lsr  ZH
		eor  ZH, r0
		bst  ZH, 0
	7:
		/* Right shift 15-bit register and insert feedback into bit14. */
		ldd ZH,Y+19
		lsr  ZH
		ror  r0
		bld  ZH, 6
		std Y+18,r0
		std Y+19,ZH
	5:
		/* NES noise gate: output volume only when LFSR bit0 is clear. */
		ldd ZH,Y+17
		sbrs r0, 0
		add  ZL, ZH
		sbrc r0, 0
		nop

.endm


.section .text.spy_inline_reset,"ax",@progbits
.global spy_inline_reset
spy_inline_reset:
    movw r26,r24
    ldi r24,SPY_INLINE_BYTES
    clr r25
.Linline_clear:
    st X+,r25
    dec r24
    brne .Linline_clear
    sbiw r26,SPY_INLINE_BYTES-SPY_INLINE_NOISE_LFSR
    ldi r24,1
    st X,r24
    adiw r26,SPY_INLINE_NOISE_DIVIDER-SPY_INLINE_NOISE_LFSR
    st X+,r24
    st X+,r24
    ldi r24,128
    st X,r24
    clr r24
    ret
.section .text.spy_inline_output,"ax",@progbits
.global spy_inline_output
spy_inline_output:
    push r28
    push r29
    movw r28,r24
    ldd r0,Y+SPY_INLINE_LAST_SAMPLE
    sts _SFR_MEM_ADDR(OCR2A),r0
    rjmp .Linline_sample
.section .text.spy_inline_sample,"ax",@progbits
.global spy_inline_sample
spy_inline_sample:
    push r28
    push r29
    movw r28,r24
.Linline_sample:
    SPY_TONAL
    SPY_NOISE
    std Y+SPY_INLINE_LAST_SAMPLE,ZL
    mov r24,ZL
    pop r29
    pop r28
    ret
