/* SMB3 2A03 oscillators adapted for Marble Madness Mode 13.
 * From demos/SpiRamTiles/audio/2a03_inline.s, 2026-10-30.
 * No SPI access or PCM. HSYNC contract: 135 cycles.
 * All 262 line calls synthesize a sample, including those in vertical sync.
 */
#include <avr/io.h>
#include <defines.h>
#define APU_MIX_PULSE1 1
#define APU_MIX_PULSE2 1
#define APU_MIX_TRIANGLE 1
#define APU_MIX_NOISE 1
.macro WAIT_CYCLES count
.rept (\count)/2
rjmp .
.endr
.rept (\count)%2
nop
.endr
.endm

#ifdef MM_CAMPAIGN_NET
#include "uart_rx.inc"
#endif

.macro TONAL
	ldi  ZL, 0x80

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

	/* NES sequence: 15..0,0..15. Expand the folded seven-bit phase before
	 * extracting four bits; otherwise it produces only levels 0..7. */
	sbrs ZH, 7
	com  ZH
	lsl  ZH
	swap ZH
	andi ZH, 0x0f
	subi ZH, 0x08
	lds  r0, ApuTriAmp
	neg  r0
	sbc  r0, r0
	and  ZH, r0
	add  ZL, ZH
#endif

.endm
.macro NOISE
#if APU_MIX_NOISE
        /* Fractional LFSR clock. The 16-bit accumulator keeps slow periods
         * accurate without quantizing them to an integer number of scanlines.
         * Carry/no-carry paths and both feedback modes take equal time. */
        lds ZH,ApuNoisePhase
        lds r0,ApuNoiseStep
        add ZH,r0
        sts ApuNoisePhase,ZH
        lds ZH,ApuNoisePhase+1
        lds r0,ApuNoiseStep+1
        adc ZH,r0
        sts ApuNoisePhase+1,ZH
        brcs 4f
        lds r0,ApuNoiseLfsr
        WAIT_CYCLES 17
        rjmp 5f
    4:
        lds r0,ApuNoiseLfsr
        /* Convert either masked tap (bit 1 or 6) into bit 0 through carry,
         * then XOR with the original bit 0. No mode-dependent branch. */
        lds ZH,ApuNoiseTapMask
        and ZH,r0
        neg ZH
        clr ZH
        adc ZH,ZH
        eor ZH,r0
        bst ZH,0
        lds ZH,ApuNoiseLfsr+1
        lsr ZH
        ror r0
        bld ZH,6
        sts ApuNoiseLfsr,r0
        sts ApuNoiseLfsr+1,ZH
        nop
	5:
		/* NES noise gate: output volume only when LFSR bit0 is clear. */
		lds  ZH, ApuNoiseAmp
		sbrs r0, 0
		add  ZL, ZH
		sbrc r0, 0
		nop
#endif

.endm


.global InitSound, update_sound, update_sound_buffer, update_sound_buffer_2
.global update_sound_buffer_fast, process_music, sound_enabled
.section .bss
sound_enabled: .space 1
.section .text
InitSound:
 jmp ApuReset
process_music:
 ret
update_sound_buffer:
update_sound_buffer_2:
update_sound_buffer_fast:
 lds r24,ApuLastSample
 sts _SFR_MEM_ADDR(OCR2A),r24
 ret
update_sound:
 lds r0,ApuLastSample
 sts _SFR_MEM_ADDR(OCR2A),r0
 sbrs ZL,0
 rjmp 1f
#ifdef MM_CAMPAIGN_NET
 MM_UART_SAVED
#else
 WAIT_CYCLES 40
#endif
 WAIT_CYCLES 14
 sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
 ldi ZL,0
1:
 /* Keep the sync mode: only a normal HSYNC raises its edge here. EQ already
  * did, and serration stays low until compare B. */
 push ZL
 TONAL
 NOISE
 pop ZH
 sbrc ZH,1
 sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
 sts ApuLastSample,ZL
#ifdef MM_CAMPAIGN_NET
 MM_UART_SAVED
#endif
 ret
