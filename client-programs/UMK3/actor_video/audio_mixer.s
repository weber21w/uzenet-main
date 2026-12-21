/*
 * MK PCM FIFO mixer; retains the null mixer sync timing exactly.
 *
 * Linked by tools/build_actors.py in place of soundMixerNull.s.
 * It supplies the symbols the kernel HSYNC/VSYNC path expects without pulling
 * in the stock channel mixer, wave tables, or music engine.
 *
 * The important part is that update_sound() still raises SYNC at fixed points.
 * The 62-cycle first wait is replaced by a register-preserving FIFO consumer.
 * Foreground code supplies already-mixed PCM, so this ISR never accesses SPI.
 */

#include <avr/io.h>
#include <defines.h>

#ifndef AUDIO_OUT_HSYNC_CYCLES
#define AUDIO_OUT_HSYNC_CYCLES 135
#endif

#ifndef NULL_MIXER_SYNC0_WAIT
#define NULL_MIXER_SYNC0_WAIT 62
#endif

#ifndef NULL_MIXER_HSYNC_WAIT
#define NULL_MIXER_HSYNC_WAIT 62
#endif

.macro SMB_NULL_WAIT_CYCLES count
	.rept \count
		nop
	.endr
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

.global mk_audio_head,mk_audio_tail,mk_audio_underflows,mk_audio_fifo
mk_audio_head: .space 1
mk_audio_tail: .space 1
mk_audio_phase: .space 1
mk_audio_underflows: .space 1
.balign 256
mk_audio_fifo: .space 256
.section .text

/* Kernel init compatibility. */
InitSound:
	ldi r24, 1
	sts sound_enabled, r24
	ret

/* Music is serviced in foreground blanking time. */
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
 * Preserves: r18, Z
 */
update_sound:
	push r18
	mov  r18, ZL

	/* First sync-high slot.  Used by pre/post equalization phases. */
    /* Exactly 62 cycles on every path, including register preservation.
     * No SPI access: scanout owns that bus during active video. */
    push r19
    push ZL
    push ZH
    lds r19,mk_audio_phase
    ldi ZL,1
    eor r19,ZL
    sts mk_audio_phase,r19
    breq .Lsample
    SMB_NULL_WAIT_CYCLES 38
    rjmp .Lsample_done
.Lsample:
    lds ZL,mk_audio_tail
    lds r19,mk_audio_head
    cp ZL,r19
    breq .Lempty
    ldi ZH,hi8(mk_audio_fifo)
    ld r19,Z
    sts _SFR_MEM_ADDR(OCR2A),r19
    inc ZL
    sts mk_audio_tail,ZL
    SMB_NULL_WAIT_CYCLES 23
    rjmp .Lsample_done
.Lempty:
    ldi r19,128
    sts _SFR_MEM_ADDR(OCR2A),r19
    lds r19,mk_audio_underflows
    inc r19
    sts mk_audio_underflows,r19
    SMB_NULL_WAIT_CYCLES 22
    rjmp .Lsample_done
.Lsample_done:
    pop ZH
    pop ZL
    pop r19
    nop
    nop
    nop
	sbrc r18, 0
	sbi  _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN

	/* If bit 0 was set, this phase is complete.  Returning here matters;
	 * staying until the HSYNC slot stretches the blanking/equalization timing.
	 */
	sbrs r18, 0
	rjmp 1f
	pop  r18
	ret

1:
	/* Second sync-high slot.  Used by the normal HSYNC phase. */
	SMB_NULL_WAIT_CYCLES NULL_MIXER_HSYNC_WAIT
	sbrc r18, 1
	sbi  _SFR_IO_ADDR(SYNC_PORT), SYNC_PIN

	pop  r18
	ret
