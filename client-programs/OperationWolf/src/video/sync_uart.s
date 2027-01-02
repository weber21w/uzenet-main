/* Four-voice DDS synthesis adapted from Contra's 2a03_inline.s.
 * GPL-3.0-or-later. Noise is scheduled before SYNC to retain our fixed 72-cycle
 * UART service. HSYNC edge 127, return 214; pre/post EQ edge 60, return 151.
 * Native mode does no SPI, SD, division or register conversion here. The
 * optional local backend substitutes a fixed-cost PCM ring consumer.
 */
#include <avr/io.h>
#include <defines.h>
.macro WAIT_NOPS count
 .rept \count
 nop
 .endr
.endm
.section .bss.wolf_audio_hot,"aw",@nobits
.global sound_enabled,mixer,wolf_audio_hot
/* Stock mixer is disabled; compatibility symbols share the unused reset
 * latch. No stock mixer state is allocated. */
.set sound_enabled,ApuReset
.set mixer,ApuReset
wolf_audio_hot:
.global ApuPulse1StepLo,ApuPulse1StepHi,ApuPulse1Amp,ApuPulse1DutyLimit
ApuPulse1StepLo: .space 1
ApuPulse1StepHi: .space 1
ApuPulse1Amp: .space 1
ApuPulse1DutyLimit: .space 1
ApuPulse2StepLo: .space 1
ApuPulse2StepHi: .space 1
ApuPulse2Amp: .space 1
ApuPulse2DutyLimit: .space 1
ApuTriStepLo: .space 1
ApuTriStepHi: .space 1
ApuTriAmp: .space 1
ApuNoiseAmp: .space 1
ApuNoiseReload8: .space 1
ApuNoiseMode: .space 1
ApuDac: .space 1
ApuReset: .space 1
.global ApuPulse1PhaseLo,ApuPulse2PhaseLo,ApuTriPhaseLo
ApuPulse1PhaseLo: .space 1
ApuPulse1PhaseHi: .space 1
ApuPulse2PhaseLo: .space 1
ApuPulse2PhaseHi: .space 1
ApuTriPhaseLo: .space 1
ApuTriPhaseHi: .space 1
ApuNoiseLfsr: .space 2
ApuNoiseDivider8: .space 1
ApuLastSample: .space 1
.section .text
.global InitSound,process_music,update_sound
.global update_sound_buffer,update_sound_buffer_2,update_sound_buffer_fast
InitSound:
 ldi r24,128
 sts ApuLastSample,r24
 ldi r24,96
 sts ApuDac,r24
 ldi r24,1
 sts ApuNoiseLfsr,r24
 sts ApuNoiseDivider8,r24
 sts ApuNoiseReload8,r24
process_music:
update_sound_buffer:
update_sound_buffer_2:
update_sound_buffer_fast:
 ret
update_sound:
 sbic _SFR_IO_ADDR(GPIOR0),0
 rjmp WolfCoprocMix
 lds r0,ApuLastSample
 sts _SFR_MEM_ADDR(OCR2A),r0
 cpi ZL,4
 breq .Lvertical_pad
 sbrs ZL,0
 rjmp .Lnormal
 WAIT_NOPS 50
 sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
 push r18
 rjmp .Lpublish_uart
.Lvertical_pad:
 nop
.Lvertical_uart:
 /* Service every full scanline through pre/equalization/post sync too.
  * A 115200-baud reply can overrun the two-byte hardware FIFO if reception
  * stops for the whole vertical interval. Save r18 as on the normal path;
  * run after the fixed sync edge so its phase is unchanged. */
 push r18
 rjmp .Lpublish_uart
.Lnormal:
 push r18
 /* Measured with the cartridge's actual kernel and SPI scanout: one cycle
  * of padding gives the physical 136-cycle edge and 214-cycle call. */
 lds ZL,ApuDac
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
	swap ZH
	andi ZH, 0x0f
	subi ZH, 0x08
	lds  r0, ApuTriAmp
	neg  r0
	sbc  r0, r0
	and  ZH, r0
	add  ZL, ZH


		/* 15-bit NES-style noise, fixed-cycle before the HSYNC rising edge.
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
		WAIT_NOPS 23
		rjmp 5f
	4:
		lds  ZH, ApuNoiseReload8
		sts  ApuNoiseDivider8, ZH
		lds  r0, ApuNoiseLfsr

		/* Select bit1 or bit6 feedback tap.  Both tap paths are cycle-balanced. */
		lds  ZH, ApuNoiseMode
		andi ZH,128
		brne 6f
		mov  ZH, r0
		lsr  ZH
		eor  ZH, r0
		WAIT_NOPS 3
		bst  ZH, 0
		rjmp 7f
	6:
		mov  ZH, r0
		swap ZH
		lsr  ZH
		lsr  ZH
		WAIT_NOPS 2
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


 sts ApuLastSample,ZL
 sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
.Lpublish_uart:
 rcall .Luart
 pop r18
 ret
.Luart:
#include "uartFast.s"
 ret

#include "coproc_mixer.inc"
