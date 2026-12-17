/*
 * Oregon Trail minimal audio/timing core
 * --------------------------------------
 * Replaces the stock Uzebox sound engine for this game.
 *
 * The original MECC landmark/departure music is monophonic Apple-II speaker
 * data.  A single 16-bit phase accumulator now recreates that square-wave tone
 * inside cycles that were previously reserved as delay; scanline timing stays
 * exactly unchanged.  Noise/SFX voices can still be added later if needed.
 *
 * Kernel contracts satisfied here:
 *   update_sound  - called from the sync engine every line / EQ pulse
 *   process_music - called once per VSYNC
 *   sound_enabled - initialized by uzeboxCore.c
 *   mixer         - uzeboxCore.c clears CHANNELS volume bytes at boot
 *   tr4_*         - uzeboxCore.c initializes the legacy noise state at boot
 *
 * Build contract:
 *   SOUND_MIXER == MIXER_TYPE_INLINE
 *   SOUND_CHANNEL_5_ENABLE == 0
 *   AUDIO_OUT_HSYNC_CYCLES == 144
 */

#include <avr/io.h>
#include <defines.h>

#if SOUND_MIXER != MIXER_TYPE_INLINE
#error "Oregon audio core requires SOUND_MIXER=MIXER_TYPE_INLINE"
#endif
#if SOUND_CHANNEL_5_ENABLE != 0
#error "Oregon audio core requires SOUND_CHANNEL_5_ENABLE=0"
#endif
#if CHANNELS != 4
#error "Oregon audio core expects four kernel-visible channel slots"
#endif
#if AUDIO_OUT_HSYNC_CYCLES != 144
#error "Oregon audio timing shell expects AUDIO_OUT_HSYNC_CYCLES=144"
#endif

.global update_sound
.global process_music
.global InitSoundPort
.global EnableSoundEngine
.global DisableSoundEngine
.global sound_enabled
.global mixer
.global tr4_barrel_lo
.global tr4_barrel_hi
.global tr4_params
.global OregonAudioSetToneStep
.global OregonAudioStopTone

/* Exact short delay. reg must be r16-r31. */
.macro OT_WAIT reg,clocks
    .if (\clocks) > 2
        ldi \reg,(\clocks)/3
        dec \reg
        brne .-4
    .endif
    .rept (\clocks) % 3
        nop
    .endr
.endm

.section .bss
/* UART polling is paid for entirely by the old 54-clock delay slot. */
.global oregon_net_rx,oregon_net_head,oregon_net_tail,oregon_net_fault
oregon_net_rx: .space 64
oregon_net_head: .space 1
oregon_net_tail: .space 1
oregon_net_fault: .space 1
.align 1
sound_enabled:
    .space 1

/* Oregon-specific one-bit tone oscillator.  Keep this before the mixer
 * label so the kernel-visible MixerStruct footprint remains exactly 28 bytes. */
oregon_tone_phase_lo: .space 1
oregon_tone_phase_hi: .space 1
oregon_tone_step_lo:  .space 1
oregon_tone_step_hi:  .space 1
oregon_tone_active:   .space 1
#if OREGON_AUDIO_SEQUENCER
oregon_sequence_remaining: .space 2
oregon_sequence_pointer: .space 2
#endif

/* Match the first 4 x 6-byte channel records used by struct MixerStruct.
 * We don't use the stock mixer semantics, but uzeboxCore.c writes the volume
 * byte at offsets 0, 6, 12 and 18 during boot. Keeping these familiar labels
 * also gives us useful state storage for the future tiny custom mixer. */
mixer:
tr1_vol:        .space 1
tr1_step_lo:    .space 1
tr1_step_hi:    .space 1
tr1_pos_frac:   .space 1
tr1_pos_lo:     .space 1
tr1_pos_hi:     .space 1

tr2_vol:        .space 1
tr2_step_lo:    .space 1
tr2_step_hi:    .space 1
tr2_pos_frac:   .space 1
tr2_pos_lo:     .space 1
tr2_pos_hi:     .space 1

tr3_vol:        .space 1
tr3_step_lo:    .space 1
tr3_step_hi:    .space 1
tr3_pos_frac:   .space 1
tr3_pos_lo:     .space 1
tr3_pos_hi:     .space 1

tr4_vol:        .space 1
tr4_params:     .space 1
tr4_barrel_lo:  .space 1
tr4_barrel_hi:  .space 1
tr4_divider:    .space 1
tr4_reserved1:  .space 1

/* Keep the complete C-visible MixerStruct footprint (24-byte channel union
 * plus 16-bit pcmLoopLength and 16-bit pcmLoopEnd pointer), even though the
 * Oregon mixer does not use PCM. */
mixer_pcmLoopLength_lo: .space 1
mixer_pcmLoopLength_hi: .space 1
mixer_pcmLoopEnd_lo:    .space 1
mixer_pcmLoopEnd_hi:    .space 1

.section .text

/* VSYNC hook. No stock MIDI/patch processing is linked. */
process_music:
    ret

/* Optional compatibility helpers. */
InitSoundPort:
    ldi r24,0x80
    sts _SFR_MEM_ADDR(OCR2A),r24
    ret

EnableSoundEngine:
    ldi r24,1
    sts sound_enabled,r24
    ret

DisableSoundEngine:
    clr r24
    sts sound_enabled,r24
    rjmp OregonAudioStopTone

/* C ABI: uint16_t step arrives in r25:r24. */
OregonAudioSetToneStep:
#if OREGON_AUDIO_SEQUENCER
    in r19,_SFR_IO_ADDR(SREG)
    cli
    clr r18
    sts oregon_sequence_remaining,r18
    sts oregon_sequence_remaining+1,r18
#endif
    sts oregon_tone_step_lo,r24
    sts oregon_tone_step_hi,r25
    clr r18
    sts oregon_tone_phase_lo,r18
    sts oregon_tone_phase_hi,r18
    ldi r18,1
    sts oregon_tone_active,r18
#if OREGON_AUDIO_SEQUENCER
    out _SFR_IO_ADDR(SREG),r19
#endif
    ret

OregonAudioStopTone:
#if OREGON_AUDIO_SEQUENCER
    in r19,_SFR_IO_ADDR(SREG)
    cli
#endif
    clr r24
    sts oregon_tone_active,r24
#if OREGON_AUDIO_SEQUENCER
    sts oregon_sequence_remaining,r24
    sts oregon_sequence_remaining+1,r24
#endif
    ldi r24,0x80
    sts _SFR_MEM_ADDR(OCR2A),r24
#if OREGON_AUDIO_SEQUENCER
    out _SFR_IO_ADDR(SREG),r19
#endif
    ret

#if OREGON_AUDIO_SEQUENCER
.global OregonAudioStartSequence
.global OregonAudioSequenceBusy
OregonAudioStartSequence:
    in r19,_SFR_IO_ADDR(SREG)
    cli
    sts oregon_sequence_pointer,r24
    sts oregon_sequence_pointer+1,r25
    clr r18
    sts oregon_tone_active,r18
    sts oregon_tone_phase_lo,r18
    sts oregon_tone_phase_hi,r18
    sts oregon_sequence_remaining+1,r18
    ldi r18,1
    sts oregon_sequence_remaining,r18
    out _SFR_IO_ADDR(SREG),r19
    ret

OregonAudioSequenceBusy:
    in r19,_SFR_IO_ADDR(SREG)
    cli
    lds r24,oregon_sequence_remaining
    lds r18,oregon_sequence_remaining+1
    or r24,r18
    out _SFR_IO_ADDR(SREG),r19
    ret
#endif

/*
 * update_sound
 * ------------
 * In: ZL = video sync phase
 *       bit 0: pre/post-EQ pulse, raise SYNC at 68 clocks
 *       bit 1: HSYNC pulse,       raise SYNC at 136 clocks
 *       value 4 is the EQ-pulse timing call; COMPB restores SYNC there.
 *
 * HSync path is EXACTLY 144 cycles including RET, matching the stock inline
 * no-PCM/no-UART ABI used by uzeboxVideoEngineCore.s for timing compensation.
 *
 * HSync cycle map, measured from function entry:
 *    0..58 : reserved/custom-audio slot A
 *       60 : pre/post-EQ SBI starts when bit 0 is set
 *   61..125: reserved/custom-audio slot B on the HSYNC path
 *      127 : HSYNC SBI starts when bit 1 is set
 *  129..143: silence output / epilogue
 *
 * Caller adds 9 clocks from the HSYNC CBI to function entry, therefore the
 * HSYNC SBI begins at 9 + 127 = 136 clocks as required.
 *
 * Destroys only Z and flags; r18 is preserved.
 */
update_sound:
    push r18                        /* 2 */
    push r0                         /* 2 */
    mov  r18,ZL                    /* 1 : preserve sync phase */
    /* Exactly 54 clocks on empty, received, full and line-error paths.
     * Only Z/r0/flags are touched; both data registers were already saved.
     * Keeping this in update_sound services UART during HGR and vblank alike. */
    lds ZL,_SFR_MEM_ADDR(UCSR0A)
    sbrs ZL,RXC0
    rjmp .Lnet_empty
    lds r0,_SFR_MEM_ADDR(UDR0)
    andi ZL,(1<<FE0)|(1<<DOR0)|(1<<UPE0)
    breq .Lnet_received
    ldi ZL,1
    sts oregon_net_fault,ZL
    OT_WAIT ZL,41
    rjmp .Lnet_done
.Lnet_received:
    lds ZL,oregon_net_head
    ldi ZH,0
    subi ZL,lo8(-(oregon_net_rx))
    sbci ZH,hi8(-(oregon_net_rx))
    st Z,r0
    lds ZL,oregon_net_head
    inc ZL
    andi ZL,63
    lds ZH,oregon_net_tail
    cp ZL,ZH
    breq .Lnet_full
    sts oregon_net_head,ZL
    OT_WAIT ZL,26
    rjmp .Lnet_done
.Lnet_full:
    ldi ZL,1
    sts oregon_net_fault,ZL
    OT_WAIT ZL,24
    rjmp .Lnet_done
.Lnet_empty:
    OT_WAIT ZL,49
.Lnet_done:

    /* Pre/post-EQ: caller enters 8 clocks after CBI; SBI starts at local 60,
     * yielding the required 68-clock low pulse. */
    sbrc r18,0
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN

    /* 24 fixed clocks of real audio work, replacing part of the old delay.
     * A 16-bit phase accumulator is enough for the original MECC music, which
     * is strictly monophonic Apple-II speaker tone data.  The output levels
     * are symmetric about midpoint; inactive tone emits exact 0x80 silence. */
    lds  ZL,oregon_tone_phase_lo    /* 2 */
    lds  ZH,oregon_tone_phase_hi    /* 2 */
    lds  r0,oregon_tone_step_lo     /* 2 */
    add  ZL,r0                      /* 1 */
    lds  r0,oregon_tone_step_hi     /* 2 */
    adc  ZH,r0                      /* 1 */
    sts  oregon_tone_phase_lo,ZL    /* 2 */
    sts  oregon_tone_phase_hi,ZH    /* 2 : subtotal 14 */
    lds  r0,oregon_tone_active      /* 2 */
    tst  r0                         /* 1 */
    breq .Ltone_silent              /* 1 active / 2 silent */
    andi ZH,0x80                    /* active path: 6 clocks after branch */
    lsr  ZH
    subi ZH,0xa0                    /* 0 -> 0x60, 0x40 -> 0xa0 */
    mov  r0,ZH
    rjmp .Ltone_ready
.Ltone_silent:
    ldi  ZH,0x80                    /* silent path padded to same 24 clocks */
    mov  r0,ZH
    nop
    nop
    nop
.Ltone_ready:

#if OREGON_AUDIO_SEQUENCER
    /* All three paths take 41 clocks, including saving/restoring the PWM
     * sample in r0. Z and flags are already caller-clobbered by this ABI. */
    push r0
    lds ZL,oregon_sequence_remaining
    lds ZH,oregon_sequence_remaining+1
    sbiw ZL,0
    breq .Lseq_idle
    sbiw ZL,1
    breq .Lseq_event
    sts oregon_sequence_remaining,ZL
    sts oregon_sequence_remaining+1,ZH
    OT_WAIT ZL,21
    rjmp .Lseq_done
.Lseq_idle:
    OT_WAIT ZL,27
    rjmp .Lseq_done
.Lseq_event:
    lds ZL,oregon_sequence_pointer
    lds ZH,oregon_sequence_pointer+1
    ld r0,Z+
    sts oregon_tone_step_lo,r0
    ld r0,Z+
    sts oregon_tone_step_hi,r0
    sts oregon_tone_active,r0
    ld r0,Z+
    sts oregon_sequence_remaining,r0
    ld r0,Z+
    sts oregon_sequence_remaining+1,r0
    sts oregon_sequence_pointer,ZL
    sts oregon_sequence_pointer+1,ZH
.Lseq_done:
    pop r0
#else
    OT_WAIT ZL,41                  /* audio 24 + wait 41 == old wait 65 */
#endif

    /* HSYNC: caller enters 9 clocks after CBI; SBI starts at local 127,
     * yielding the required 136-clock low pulse. */
    sbrc r18,1
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN

    sts _SFR_MEM_ADDR(OCR2A),r0
    OT_WAIT ZL,5
    pop r0
    pop r18
    ret
