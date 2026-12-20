/*
 * R.C. Pro-Am Mode 18 staged scanline ADPCM mixer -- Pass 215.
 *
 * Keep the hardware-proven conventional hsync_pulse() / Mode-18 raster shell.
 * VSync stages one frame (253 symbols) of music and SFX from SPI RAM into SRAM.
 * Normal HSync decodes one symbol from each SRAM stream.  There is therefore
 * NO audio SPI activity during active video and NO 262-sample PCM decode burst
 * competing with sprite/camera preparation in VBlank.
 *
 * Timing is intentionally identical to soundMixerVsyncControl.s:
 *   normal HSync: 135 cycles
 *   pre/post EQ:    68 cycles
 */
#include <avr/io.h>
#include <defines.h>

#if AUDIO_OUT_HSYNC_CYCLES != 135
#error staged Mode18 mixer requires AUDIO_OUT_HSYNC_CYCLES=135
#endif
#if AUDIO_OUT_VSYNC_CYCLES != 68
#error staged Mode18 mixer requires AUDIO_OUT_VSYNC_CYCLES=68
#endif
#if SCROLLING != 0
#error staged Mode18 mixer requires SCROLLING=0
#endif

.global update_sound_buffer
.global update_sound_buffer_2
.global update_sound_buffer_fast
.global process_music
.global update_sound
.global MixSound
.global sound_enabled

.extern M18StageAudioVsyncService
.extern m18_stage_music_ptr
.extern m18_stage_sfx_ptr
.extern m18_stage_music_acc
.extern m18_stage_music_state
.extern m18_stage_sfx_acc
.extern m18_stage_sfx_state
.extern m18_stage_sfx_active
.extern m18_stage_running

.equ SYNC_IO, _SFR_IO_ADDR(SYNC_PORT)

.section .bss
sound_enabled: .space 1

.section .text

/* The kernel calls MixSound during VSync for inline mixers. */
MixSound:
    jmp M18StageAudioVsyncService
process_music:
    ret

/* Compatibility stubs retained for non-LTO kernel references. */
update_sound_buffer:
update_sound_buffer_fast:
    ldi ZL,6
1:  dec ZL
    brne 1b
    nop
    nop
    ret
update_sound_buffer_2:
    ldi ZL,19
1:  dec ZL
    brne 1b
    nop
    ret

/* Exact N-cycle pad using r18, which update_sound saves. */
.macro STAGE_PAD CYCLES
    .if (\CYCLES) >= 3
        ldi r18,((\CYCLES)/3)
1:      dec r18
        brne 1b
    .endif
    .rept ((\CYCLES)%3)
        nop
    .endr
.endm

/* 34 cycles: fetch one already-unpacked 4-bit symbol from SRAM, advance the
 * frame pointer, then run the exact compact MegaBomber music LUT. */
.macro STAGE_MUSIC_DECODE
    lds  ZL,m18_stage_music_ptr      /* 2 */
    lds  ZH,m18_stage_music_ptr+1    /* 4 */
    ld   r17,Z+                      /* 6 */
    sts  m18_stage_music_ptr,ZL      /* 8 */
    sts  m18_stage_music_ptr+1,ZH    /* 10 */
    lsl  r17                         /* 11: 2-byte LUT entry */
    lds  r18,m18_stage_music_state   /* 13 */
    ldi  ZH,32                       /* 14 */
    mul  r18,ZH                      /* 16 */
    movw ZL,r0                       /* 17 */
    clr  r1                          /* 18 */
    add  ZL,r17                      /* 19 */
    subi ZL,lo8(-(spiram_adpcm4_music_lut)) /* 20 */
    sbci ZH,hi8(-(spiram_adpcm4_music_lut)) /* 21 */
    lpm  r0,Z+                       /* 24 */
    lpm  r18,Z                       /* 27 */
    sts  m18_stage_music_state,r18   /* 29 */
    lds  r16,m18_stage_music_acc     /* 31 */
    add  r16,r0                      /* 32 */
    sts  m18_stage_music_acc,r16     /* 34 */
.endm

/* 34 cycles: one already-unpacked 2-bit SFX symbol + exact MegaBomber
 * precedent-scaling state table. */
.macro STAGE_SFX_DECODE
    lds  ZL,m18_stage_sfx_ptr        /* 2 */
    lds  ZH,m18_stage_sfx_ptr+1      /* 4 */
    ld   r17,Z+                      /* 6 */
    sts  m18_stage_sfx_ptr,ZL        /* 8 */
    sts  m18_stage_sfx_ptr+1,ZH      /* 10 */
    lsl  r17                         /* 11 */
    lds  r18,m18_stage_sfx_state     /* 13 */
    ldi  ZH,8                        /* 14 */
    mul  r18,ZH                      /* 16 */
    movw ZL,r0                       /* 17 */
    clr  r1                          /* 18 */
    add  ZL,r17                      /* 19 */
    subi ZL,lo8(-(spiram_adpcm4_aux_lut)) /* 20 */
    sbci ZH,hi8(-(spiram_adpcm4_aux_lut)) /* 21 */
    lpm  r0,Z+                       /* 24 */
    lpm  r18,Z                       /* 27 */
    sts  m18_stage_sfx_state,r18     /* 29 */
    lds  r16,m18_stage_sfx_acc       /* 31 */
    add  r16,r0                      /* 32 */
    sts  m18_stage_sfx_acc,r16       /* 34 */
.endm

/*
 * In: ZL = 1 pre/post-EQ, 2 normal HSync, 4 double-rate sync pulse.
 * Destroys ZH exactly as the normal kernel mixer ABI permits.
 */
update_sound:
    /* Keep the non-HSync phases on the exact hardware-proven 68-cycle tail. */
    sbrs ZL,1
    rjmp .Lstage_vsync

    /* HSync dispatcher.  Preserve r18 before looking at the staged-audio gate;
     * the stock mixer ABI preserves r16/r17/r18/ZL. */
    push r18                         /* 2 */
    lds  r18,m18_stage_running      /* 4 */
    tst  r18                         /* 5 */
    brne .Lstage_running             /* running=7, silent=6 */

.Lstage_silent:
    /* Silent/loading path deliberately arrives at the stock sync tail at
     * EXACTLY cycle 59, just like soundMixerVsyncControl.s.  This is stronger
     * than merely making the whole function 135 cycles: the sync edge occurs
     * at the same internal phase as the hardware-proven mixer. */
    push r16                         /* 8 */
    push r17                         /* 10 */
    push ZL                          /* 12 */
    ldi  r16,128                     /* 13 */
    sts  _SFR_MEM_ADDR(OCR2A),r16    /* 15 */
    STAGE_PAD 36                     /* 51 */
    pop  ZL                          /* 53 */
    pop  r17                         /* 55 */
    pop  r16                         /* 57 */
    pop  r18                         /* 59 */
    rjmp .Lstage_sync_tail

.Lstage_running:
    /* Entry is cycle 7. Save the rest of the stock ABI, including ZL; the
     * decoder is free to use Z as a LUT/source pointer after this point. */
    push r16                         /* 9 */
    push r17                         /* 11 */
    push ZL                          /* 13 */
    clr  r1                          /* 14 */

    STAGE_MUSIC_DECODE               /* 48 */

    /* Active and inactive SFX paths are both 40 cycles including the final
     * RJMP into the common mix block. */
    lds  r16,m18_stage_sfx_active    /* 50 */
    tst  r16                         /* 51 */
    breq .Lstage_sfx_silent          /* active=52 / silent=53 */
    STAGE_SFX_DECODE                 /* active -> 86 */
    rjmp .Lstage_mix_entry           /* 88 */

.Lstage_sfx_silent:
    lds  r16,m18_stage_music_acc     /* 55 */
    sts  m18_stage_sfx_acc,r16       /* 57 */
    STAGE_PAD 29                     /* 86 */
    rjmp .Lstage_mix_entry           /* 88 */

.Lstage_mix_entry:
    lds  r16,m18_stage_music_acc     /* 90 */
    lds  r17,m18_stage_sfx_acc       /* 92 */
    lsr  r16                         /* 93 */
    lsr  r17                         /* 94 */
    add  r16,r17                     /* 95 */
    sts  _SFR_MEM_ADDR(OCR2A),r16    /* 97 */

    pop  ZL                          /* 99 */
    pop  r17                         /* 101 */
    pop  r16                         /* 103 */
    pop  r18                         /* 105 */

    /* Same HSync edge/return point as the 135-cycle control mixer.  The
     * running decoder needs 24 pad cycles from its cycle-105 restore point. */
    STAGE_PAD 24                     /* 129 */
    sbi  SYNC_IO,SYNC_PIN            /* edge at the proven HSync phase */
    ret                              /* exact 135-cycle HSync ABI */

.Lstage_vsync:
    /* soundMixerVsyncControl reaches its proven sync tail after 59 function
     * cycles. The branch to here cost 3, so make this body exactly 56. */
    push r16                         /* 2 */
    push r17                         /* 4 */
    push r18                         /* 6 */
    lds  r16,m18_stage_music_acc     /* 8 */
    sts  _SFR_MEM_ADDR(OCR2A),r16    /* 10 */
    STAGE_PAD 40                     /* 50 */
    pop  r18                         /* 52 */
    pop  r17                         /* 54 */
    pop  r16                         /* 56; front3 -> 59 */

.Lstage_sync_tail:
    /* Exact proven sync tail from soundMixerVsyncControl.s.  Silent/loading
     * HSync arrives here at cycle 59 with original ZL restored. */
    sbrc ZL,0
    sbi  SYNC_IO,SYNC_PIN
    sbrs ZL,0
    rjmp .+2
    ret

    ldi  ZH,20
1:  dec  ZH
    brne 1b
    rjmp .

    sbrc ZL,1
    sbi  SYNC_IO,SYNC_PIN
    sbrs ZL,1
    rjmp .
    ret

#include "generated/spiram_adpcm4_music_lut.inc"
#include "generated/spiram_adpcm4_aux_lut.inc"
