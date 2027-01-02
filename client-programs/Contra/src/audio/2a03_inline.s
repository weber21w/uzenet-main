/*
 * Uzebox 2A03 inline mixer.
 *
 * Stock Uzebox music/mixer is disabled.  The source sound engine writes NES APU
 * registers through Write2A03(); 2a03.c converts those writes into hot
 * phase-step and amplitude bytes used here during HSYNC.
 *
 * This pass keeps the custom SOUND_MIXER=3 hook cycle-safe first.  The HSYNC
 * routine keeps every runtime path to the SYNC raise point cycle-balanced.  Any new
 * channel code must use fixed-cost work or balanced skip pairs; otherwise the
 * display will pulse with the music.
 */

#include <avr/io.h>
#include <defines.h>

#ifndef AUDIO_OUT_HSYNC_CYCLES
#define AUDIO_OUT_HSYNC_CYCLES 175
#endif
#ifndef AUDIO_OUT_VSYNC_CYCLES
#define AUDIO_OUT_VSYNC_CYCLES 66
#endif

/* Base 1 sets these: the level the sum starts from, and a triangle twice as
 * wide (-16..15), closer to the NES balance between the channels. */
#ifndef APU_MIX_BASE
#define APU_MIX_BASE 0x80
#endif
#ifndef APU_TRI_WIDE
#define APU_TRI_WIDE 0
#endif

#ifndef APU_MIX_PULSE1
#define APU_MIX_PULSE1 1
#endif

#ifndef APU_MIX_PULSE2
#define APU_MIX_PULSE2 1
#endif

#ifndef APU_MIX_TRIANGLE
#define APU_MIX_TRIANGLE 1
#endif

#ifndef APU_MIX_NOISE
#define APU_MIX_NOISE 1
#endif

#ifndef APU_HSYNC_MIX_WAIT
#define APU_HSYNC_MIX_WAIT 0
#endif

#ifndef APU_PREEQ_SYNC_WAIT
#define APU_PREEQ_SYNC_WAIT 54
#endif

#ifndef APU_HSYNC_FRONT_WAIT
#define APU_HSYNC_FRONT_WAIT 46
#endif

/*
 * Enhanced-kernel timing contract.
 *
 * AUDIO_OUT_* is the TOTAL update_sound() cost, including RET.  It is not the
 * cycle at which SYNC rises.  The normal-HSYNC rising edge must start 127
 * cycles after update_sound entry; the kernel's CBI/LDI/RJMP/CALL lead-in then
 * places the physical edge at the normal ~136-cycle HSYNC width.
 *
 * Default HSync total:
 *   dispatch 9 + front wait 46 + center 1 + P1 23 + P2 23 + triangle 25
 *   + SBI 2 + noise 40 + sample store 2 + tail wait 0 + RET 4 = 175.
 * Pre/post-EQ edge / total:
 *   sample output 4 + bit-0 dispatch 2 + wait 54 = 60 cycles to SBI.
 *   The kernel spends 8 cycles from its CBI through the CALL, so this lands
 *   the physical rising edge at the stock 68-cycle pre/post-EQ point.
 *   Adding SBI 2 + RET 4 makes the complete update_sound() call 66 cycles.
 */
#define APU_HSYNC_EDGE_ENTRY_CYCLES \
    (10 + APU_HSYNC_FRONT_WAIT + \
     (23 * APU_MIX_PULSE1) + (23 * APU_MIX_PULSE2) + \
     (25 * APU_MIX_TRIANGLE))
#define APU_HSYNC_TOTAL_CYCLES \
    (50 + APU_HSYNC_FRONT_WAIT + APU_HSYNC_MIX_WAIT + \
     (23 * APU_MIX_PULSE1) + (23 * APU_MIX_PULSE2) + \
     (25 * APU_MIX_TRIANGLE) + (40 * APU_MIX_NOISE))
#define APU_PREEQ_EDGE_ENTRY_CYCLES (6 + APU_PREEQ_SYNC_WAIT)
#define APU_VSYNC_TOTAL_CYCLES (12 + APU_PREEQ_SYNC_WAIT)

#if APU_HSYNC_EDGE_ENTRY_CYCLES != 127
#error 2A03 HSync edge must be 127 cycles from update_sound entry; retune APU_HSYNC_FRONT_WAIT
#endif
#if APU_PREEQ_EDGE_ENTRY_CYCLES != 60
#error 2A03 pre/post-EQ edge must be 60 cycles from update_sound entry; retune APU_PREEQ_SYNC_WAIT
#endif
#if AUDIO_OUT_HSYNC_CYCLES != APU_HSYNC_TOTAL_CYCLES
#error AUDIO_OUT_HSYNC_CYCLES must equal the total 2A03 update_sound HSync cost
#endif
#if AUDIO_OUT_VSYNC_CYCLES != APU_VSYNC_TOTAL_CYCLES
#error AUDIO_OUT_VSYNC_CYCLES must equal the total 2A03 pre/post-EQ cost
#endif

.macro APU_WAIT_CYCLES count
	.rept \count
		nop
	.endr
.endm

.global InitSound
.global update_sound
.global update_sound_buffer
.global update_sound_buffer_2
.global update_sound_buffer_fast
.global process_music
.global sound_enabled
.global mixer

.extern ApuLastSample
.extern ApuPulse1PhaseLo
.extern ApuPulse1PhaseHi
.extern ApuPulse1StepLo
.extern ApuPulse1StepHi
.extern ApuPulse1Amp
.extern ApuPulse1DutyLimit
.extern ApuPulse2PhaseLo
.extern ApuPulse2PhaseHi
.extern ApuPulse2StepLo
.extern ApuPulse2StepHi
.extern ApuPulse2Amp
.extern ApuPulse2DutyLimit
.extern ApuTriPhaseLo
.extern ApuTriPhaseHi
.extern ApuTriStepLo
.extern ApuTriStepHi
.extern ApuTriAmp
.extern ApuNoiseAmp
.extern ApuNoiseLfsr
.extern ApuNoiseMode
.extern ApuNoiseDivider8
.extern ApuNoiseReload8

.section .bss
sound_enabled: .space 1
mixer: .space 1

.section .text

process_music:
	ret

InitSound:
	ldi r24, 1
	sts sound_enabled, r24
	ldi r24, 0x80
	sts ApuLastSample, r24
	ret

update_sound_buffer:
update_sound_buffer_2:
update_sound_buffer_fast:
	lds r24, ApuLastSample
	sts _SFR_MEM_ADDR(OCR2A), r24
	ret

/*
 * Safe custom HSYNC mixer hook.
 *
 * The kernel's inline/custom sound path is also responsible for raising SYNC
 * back high at precise cycle positions.  A full per-HSYNC APU mix routine here
 * held SYNC low until after the audio work and broke video lock.  Keep this
 * hook deliberately small and cycle-shaped like the stock inline mixer:
 *
 *   ZL bit 0: pre/post-eq sync high near the 68-cycle point
 *   ZL bit 1: hsync high near the 136-cycle point
 *   ZL bit 2: serration/equalization path; do not raise SYNC here
 *
 * In:       ZL = video phase
 * Destroys: ZH, r0, flags.  Z/r0 are saved by the kernel ISR wrapper.
 */
update_sound:
	/* Output the sample generated on the previous HSYNC.  The ISR already
	 * saved r0/Z, so keep this routine hot: use only r0 and ZH as scratch.
	 */
	lds  r0, ApuLastSample
	sts  _SFR_MEM_ADDR(OCR2A), r0

		/* Normal HSYNC and pre/post-equalization use independent delays. */
		sbrs ZL, 0
		rjmp 1f
		APU_WAIT_CYCLES APU_PREEQ_SYNC_WAIT
		sbi  _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN

	1:
		/* Every call synthesizes the next sample, so the voices keep running
		 * through vertical sync instead of holding one level for nine lines.
		 * T is set only on normal HSYNC, whose rising edge is raised below;
		 * EQ has already raised its edge and serration must stay low.
		 */
		bst  ZL, 1
		APU_WAIT_CYCLES APU_HSYNC_FRONT_WAIT

	/* Pulse and triangle synthesis in the HSYNC low slot.
     * Pulse duty comes from $4000/$4004. Triangle phase is folded into
     * a centered 4-bit ramp, contributing -8..+7 to the sample.
     */
	ldi  ZL, APU_MIX_BASE

#if APU_MIX_PULSE1
	/* Pulse 1: phase += step, output amp while phase < duty_limit. */
	lds  ZH, ApuPulse1PhaseLo
	lds  r0, ApuPulse1StepLo
	add  ZH, r0
	sts  ApuPulse1PhaseLo, ZH
	lds  ZH, ApuPulse1PhaseHi
	lds  r0, ApuPulse1StepHi
	adc  ZH, r0
	sts  ApuPulse1PhaseHi, ZH
	lds  r0, ApuPulse1DutyLimit
	cp   ZH, r0
	clr  r0
	sbc  r0, r0
	lds  ZH, ApuPulse1Amp
	and  ZH, r0
	add  ZL, ZH
#endif

#if APU_MIX_PULSE2
	/* Pulse 2: same oscillator, with its own duty threshold. */
	lds  ZH, ApuPulse2PhaseLo
	lds  r0, ApuPulse2StepLo
	add  ZH, r0
	sts  ApuPulse2PhaseLo, ZH
	lds  ZH, ApuPulse2PhaseHi
	lds  r0, ApuPulse2StepHi
	adc  ZH, r0
	sts  ApuPulse2PhaseHi, ZH
	lds  r0, ApuPulse2DutyLimit
	cp   ZH, r0
	clr  r0
	sbc  r0, r0
	lds  ZH, ApuPulse2Amp
	and  ZH, r0
	add  ZL, ZH
#endif

#if APU_MIX_TRIANGLE
	/* Triangle approximation, fixed-cycle.
	 *
	 * Do not branch on ApuTriAmp here.  Branching on whether triangle is
	 * currently audible moves the SYNC raise point and makes HSYNC pulse with
	 * the music.  Always advance/fold the phase, then mask the signed triangle
	 * offset to zero when the frame-side gate says the channel is silent.
	 */
	lds  ZH, ApuTriPhaseLo
	lds  r0, ApuTriStepLo
	add  ZH, r0
	sts  ApuTriPhaseLo, ZH
	lds  ZH, ApuTriPhaseHi
	lds  r0, ApuTriStepHi
	adc  ZH, r0
	sts  ApuTriPhaseHi, ZH
	sbrc ZH, 7
	com  ZH
#if APU_TRI_WIDE
	lsr  ZH
	lsr  ZH
	subi ZH, 0x10
#else
	swap ZH
	andi ZH, 0x0f
	subi ZH, 0x08
#endif
	lds  r0, ApuTriAmp
	neg  r0
	sbc  r0, r0
	and  ZH, r0
	add  ZL, ZH
#endif

	/* End the video sync pulse before the longer noise update.  Pulse 1/2 and
	 * triangle intentionally occupy the low-pulse slot; noise is post-edge work.
	 * With the default 46-cycle front wait this SBI begins exactly 127 cycles
	 * after update_sound entry.
	 */
	brtc .+2
	sbi  _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN

#if APU_MIX_NOISE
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
		lds  ZH, ApuNoiseDivider8
		dec  ZH
		breq 4f
		sts  ApuNoiseDivider8, ZH
		lds  r0, ApuNoiseLfsr
		APU_WAIT_CYCLES 24
		rjmp 5f
	4:
		lds  ZH, ApuNoiseReload8
		sts  ApuNoiseDivider8, ZH
		lds  r0, ApuNoiseLfsr

		/* Select bit1 or bit6 feedback tap.  Both tap paths are cycle-balanced. */
		lds  ZH, ApuNoiseMode
		tst  ZH
		brne 6f
		mov  ZH, r0
		lsr  ZH
		eor  ZH, r0
		APU_WAIT_CYCLES 4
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
		lds  ZH, ApuNoiseLfsr+1
		lsr  ZH
		ror  r0
		bld  ZH, 6
		sts  ApuNoiseLfsr, r0
		sts  ApuNoiseLfsr+1, ZH
	5:
		/* NES noise gate: output volume only when LFSR bit0 is clear. */
		lds  ZH, ApuNoiseAmp
		sbrs r0, 0
		add  ZL, ZH
		sbrc r0, 0
		nop
#endif

	/* Optional fifth voice: pre-resampled DPCM percussion from an SRAM ring.
     * Fixed 32 added cycles on every HSYNC, including wrap and the empty-ring
     * diagnostic. No SPI in ISR. */
	sts  ApuLastSample, ZL
	lds  ZL, pcm_tail
	lds  ZH, pcm_tail+1
	lds  r0, pcm_head_address
	cp   ZL, r0
	lds  r0, pcm_head_address+1
	cpc  ZH, r0
	brne .Lpcm_nonempty
	lds  r0, pcm_underruns
	inc  r0
	sts  pcm_underruns, r0
	rjmp .Lpcm_read
.Lpcm_nonempty:
	APU_WAIT_CYCLES 6
.Lpcm_read:
	ld   r0, Z+
	cpi  ZH, hi8(pcm_ring+512)
	brne 8f
	ldi  ZH, hi8(pcm_ring)
8:
	sts  pcm_tail, ZL
	sts  pcm_tail+1, ZH
	lds  ZL, ApuLastSample
	add  ZL, r0
	sts  ApuLastSample, ZL

	/* Tail padding changes total mixer cost only.  If a pre-edge tonal channel
	 * is disabled, compensate APU_HSYNC_FRONT_WAIT so the compile-time
	 * edge assertion remains true; do not move the SBI.
	 */
	APU_WAIT_CYCLES APU_HSYNC_MIX_WAIT
	ret
