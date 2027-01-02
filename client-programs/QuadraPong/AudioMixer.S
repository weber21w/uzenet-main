/* Project-local PCM scanline mixer, using the kernel null-mixer timing ABI.
 * Replaces a 62-cycle wait with a constant-time PCM ring consumer, preserving
 * sync edges and the UART=3 fixed-time service. ADPCM is decoded in Sound.c.
 */

#include <avr/io.h>
#include <defines.h>

#ifndef AUDIO_OUT_HSYNC_CYCLES
#define AUDIO_OUT_HSYNC_CYCLES 135
#endif

#ifndef NULL_MIXER_SYNC0_WAIT
#define NULL_MIXER_SYNC0_WAIT 56
#endif

#ifndef NULL_MIXER_HSYNC_WAIT
#define NULL_MIXER_HSYNC_WAIT 62
#endif

.macro SMB_NULL_WAIT_CYCLES count

#if defined(NULL_MIXER_COMPACT_WAIT)
	/* The caller already saved r18, and the phase remains in ZL. */
	ldi r18, (\count)/3
.Lnullwait\@:
	dec r18
	brne .Lnullwait\@
	.if ((\count)%3) == 2
		rjmp .
	.elseif ((\count)%3) == 1
		nop
	.endif
#elif UART == 3
	/* Compact, cycle-identical waits. UART mode already permits Z clobbers. */
	.if (\count) >= 3
		ldi ZL, (\count)/3
.Lnullwait\@:
		dec ZL
		brne .Lnullwait\@
	.endif
	.rept (\count)%3
		nop
	.endr
#else
	.rept \count
		nop
	.endr
#endif
.endm

.global InitSound
.global process_music
.global update_sound
.global update_sound_buffer
.global update_sound_buffer_2
.global update_sound_buffer_fast
.global sound_enabled
.global mixer

.section .bss
sound_enabled:
	.space 1
mixer:
	.space 1

.section .text

/* Kernel init compatibility; hold PWM at the neutral midpoint. */
InitSound:
	ldi r24,128
	sts _SFR_MEM_ADDR(OCR2A),r24
	ldi r24, 1
	sts sound_enabled, r24
	ret

/* Null VSYNC music hook. */
process_music:
	ret

/* Null buffer hooks. */
update_sound_buffer:
update_sound_buffer_2:
update_sound_buffer_fast:
	ret

/*
 * PCM HSYNC/equalization sound hook.
 *
 * In:       ZL = video phase from uzeboxVideoEngineCore.s
 *           bit 0: pre/post-eq sync pulse; raise SYNC and return early
 *           bit 1: HSYNC pulse; raise SYNC near the normal HSYNC point
 *           bit 2: equalization/serration path; no SYNC raise here
 * Destroys: flags
 * Preserves: r18, Z (UART=0); UART=3 permits the normal r0/r1/Z clobbers.
 */
update_sound:
	push r18
#ifdef NULL_MIXER_COMPACT_WAIT
#define NULL_MIXER_PHASE ZL
	SMB_NULL_WAIT_CYCLES (NULL_MIXER_SYNC0_WAIT + 1)
#else
#define NULL_MIXER_PHASE r18
	mov  r18, ZL

	/* Include PUSH/MOV/CALL in the 68-cycle pre/post EQ pulse. */
	SMB_NULL_WAIT_CYCLES NULL_MIXER_SYNC0_WAIT
#endif
	sbrc NULL_MIXER_PHASE, 0
	sbi  _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN

	/* If bit 0 was set, this phase is complete.  Returning here matters;
	 * staying until the HSYNC slot stretches the blanking/equalization timing.
	 */
	sbrs NULL_MIXER_PHASE, 0
	rjmp 1f
	/* EQ lines still play one sample each: 262 per field, no hole. */
	push r18
	rcall qp_pcm_sample
	pop r18
#if UART == 3
	rcall uart_null_fast
#endif
	pop  r18
	ret

1:
	/* Second sync-high slot.  Used by the normal HSYNC phase. */
	push r18
	rcall qp_pcm_sample
	pop r18
	sbrc NULL_MIXER_PHASE, 1
	sbi  _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN

#if UART == 3
	rcall uart_null_fast
#endif
	pop  r18
	ret

#if UART == 3
/* CALL + fixed 66-cycle service + RET adds 73 cycles after the sync edge. */
uart_null_fast:
#include "uartFast.s"
	ret
#endif

/* CALL + 51-cycle body + RET + phase PUSH/POP = exactly 62 cycles.
 * Replaces the null mixer's second wait without moving either sync edge.
 * UART remains the original fixed 66-cycle service after SYNC. */
qp_pcm_sample:
 lds ZL,qp_audio_tail
 lds ZH,qp_audio_tail+1
 lds r0,qp_audio_head
 cp ZL,r0
 lds r0,qp_audio_head+1
 cpc ZH,r0
 breq .Lpcm_empty
 subi ZL,lo8(-(qp_audio_ring))
 sbci ZH,hi8(-(qp_audio_ring))
 ld r18,Z+
 subi ZL,lo8(qp_audio_ring)
 sbci ZH,hi8(qp_audio_ring)
 andi ZH,1
 sts qp_audio_tail,ZL
 sts qp_audio_tail+1,ZH
 sts _SFR_MEM_ADDR(OCR2A),r18
 SMB_NULL_WAIT_CYCLES 25
 rjmp .Lpcm_done
.Lpcm_empty:
 ldi r18,128
 sts _SFR_MEM_ADDR(OCR2A),r18
 lds r18,qp_audio_expected
 tst r18
 breq .Lpcm_idle
 lds r18,qp_audio_underruns
 cpi r18,255
 breq .Lpcm_saturated
 inc r18
 sts qp_audio_underruns,r18
 rjmp .Lpcm_pad
.Lpcm_saturated:
 rjmp .
 rjmp .Lpcm_pad
.Lpcm_idle:
 SMB_NULL_WAIT_CYCLES 8
.Lpcm_pad:
 SMB_NULL_WAIT_CYCLES 23
.Lpcm_done:
 ret
