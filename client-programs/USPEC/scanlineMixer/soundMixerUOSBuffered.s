/*
 * UNOS pass 17 buffered custom mixer / video pre-arm.
 *
 * The UzeMOD-style audio producer renders complete PCM banks in foreground.
 * Normal HSync only consumes one AVR-SRAM PCM byte. No audio decode and no
 * audio SPI traffic occur in HSync.
 *
 * Pass 14 stops preserving the obsolete 320-cycle ADPCM skeleton. The HSync
 * low pulse still rises at the same 136-clock point, but useful work now fills
 * the old pre-edge padding:
 *
 *   - 20 clocks: consume one PCM byte from AVR SRAM
 *   - 75 clocks: begin framebuffer SPI READ through the low address byte
 *   - SBI:       raise sync at the unchanged phase
 *   - 21 clocks: clock/read framebuffer byte 0 and launch byte 1
 *   - 17 clocks: restore registers / return
 *
 * update_sound normal-HSync path = 167 clocks exactly. Together with the
 * fixed hsync_pulse wrapper, 376x160's 1504-clock raster, 88-clock back porch and
 * 29-clock line tail/front-porch pad, the complete falling-edge-to-falling-edge line is 1820 CPU clocks.
 */
#include <avr/io.h>
#include <defines.h>

#if AUDIO_OUT_HSYNC_CYCLES != 167
#error UNOS pass14 mixer/video core requires AUDIO_OUT_HSYNC_CYCLES=167
#endif
#if AUDIO_OUT_VSYNC_CYCLES != 62
#error UNOS buffered mixer requires AUDIO_OUT_VSYNC_CYCLES=62
#endif

.global update_sound_buffer
.global update_sound_buffer_2
.global update_sound_buffer_fast
.global process_music
.global update_sound
.global MixSound
.global sound_enabled
.global mix_buf
.global mix_pos
.global mix_bank
.global mix_block
.global uos_audio_half_phase

.extern uzos_video_prearm_enable
.extern uos_audio_bank_ready
.extern uos_audio_underruns
.extern uos_audio_frame_counter

.equ SPIRAM_CS_IO,  _SFR_IO_ADDR(PORTA)
.equ SPIRAM_CS_BIT, PA4
.equ SPDR_IO,       _SFR_IO_ADDR(SPDR)
.equ SYNC_IO,       _SFR_IO_ADDR(SYNC_PORT)
.equ AUDIO_PHASE_IO,_SFR_IO_ADDR(GPIOR2)

.equ UOS_AUDIO_BANK_SAMPLES, MIX_BANK_SIZE
.equ UOS_AUDIO_BUF_SAMPLES,  MIX_BUF_SIZE

.section .bss
.balign 2
mix_buf:      .space MIX_BUF_SIZE
mix_pos:      .space 2
mix_bank:     .space 1
mix_block:    .space 1
sound_enabled:.space 1
uos_audio_half_phase:.space 1

.section .text

/* VSYNC only flips the producer/consumer bank. Foreground code fills the
 * opposite bank after WaitVsync(), like the UzeMOD custom mixer. */
MixSound:
process_music:
    /* Before UosAudioInit(), leave the producer/consumer state alone. We still
     * publish the real VSYNC frame counter so foreground scheduling can use the
     * same boundary once audio is enabled. */
    lds  r18,sound_enabled
    tst  r18
    breq .Luzos_audio_signal_frame

    /* Foreground commits an inactive bank only after all 262 bytes are ready.
     * If it misses this VSYNC deadline, repeat the current complete bank rather
     * than allowing the consumer pointer to enter a partially written bank. */
    lds  r18,uos_audio_bank_ready
    tst  r18
    breq .Luzos_audio_repeat
    clr  r18
    sts  uos_audio_bank_ready,r18

    lds  r0,mix_bank
    ldi  r18,1
    eor  r0,r18
    sts  mix_bank,r0
    lds  r0,mix_block
    inc  r0
    sts  mix_block,r0
    rjmp .Luzos_audio_signal_frame

.Luzos_audio_repeat:
    /* 262 samples have brought mix_pos to the opposite bank boundary. Rewind
     * it to the current bank start so the last known-good frame repeats. */
    lds  r0,mix_bank
    tst  r0
    brne .Luzos_audio_repeat_hi
    ldi  r18,lo8(mix_buf)
    ldi  r19,hi8(mix_buf)
    rjmp .Luzos_audio_repeat_set
.Luzos_audio_repeat_hi:
    ldi  r18,lo8(mix_buf+UOS_AUDIO_BANK_SAMPLES)
    ldi  r19,hi8(mix_buf+UOS_AUDIO_BANK_SAMPLES)
.Luzos_audio_repeat_set:
    sts  mix_pos,r18
    sts  mix_pos+1,r19
    clr  r18
    sts  uos_audio_half_phase,r18
    lds  r18,uos_audio_underruns
    inc  r18
    sts  uos_audio_underruns,r18

.Luzos_audio_signal_frame:
    /* This is the scheduler's frame boundary. It occurs before PRE/EQ/POST,
     * giving foreground the early blanking window before active video. */
    lds  r18,uos_audio_frame_counter
    inc  r18
    sts  uos_audio_frame_counter,r18
    ret

/* Exact 24-cycle public buffered-sample helper. */
update_sound_buffer:
update_sound_buffer_fast:
    lds ZL,mix_pos
    lds ZH,mix_pos+1
    ld  r16,Z+
    nop
    sts _SFR_MEM_ADDR(OCR2A),r16
    ldi r16,hi8(UOS_AUDIO_BUF_SAMPLES+mix_buf)
    cpi ZL,lo8(UOS_AUDIO_BUF_SAMPLES+mix_buf)
    cpc ZH,r16
    ldi r16,lo8(mix_buf)
    ldi r17,hi8(mix_buf)
    brlo .+2
    movw ZL,r16
    sts mix_pos,ZL
    sts mix_pos+1,ZH
    ret

/* PRE-EQ/EQ/POST-EQ run at twice the line rate. Output the current PCM
 * sample on both half-lines and advance the buffer pointer on every second
 * call. The DAC therefore changes at the normal line rate and exactly nine
 * additional samples are consumed across the 18 half-lines. Together with
 * 253 normal HSyncs this drains the stock 262-sample MIX_BANK_SIZE each frame.
 *
 * This path is exactly 62 clocks, preserving all established VSYNC widths.
 * ZL is intentionally scratch-compatible with the original helper; r16-r18
 * and ZH are preserved. */
update_sound_buffer_2:
    push r16                                /* 2 */
    push r17                                /* 2 */
    push r18                                /* 2 */
    push ZH                                 /* 2 = 8 */
    lds  r18,uos_audio_half_phase           /* 2 */
    lds  ZL,mix_pos                         /* 2 */
    lds  ZH,mix_pos+1                       /* 2 */
    ld   r16,Z                              /* 2 */
    sts  _SFR_MEM_ADDR(OCR2A),r16           /* 2 = 18 */
    clr  r1                                 /* 1: ISR leaves r1 non-zero */
    add  ZL,r18                             /* 1 */
    adc  ZH,r1                              /* 1 */
    ldi  r16,hi8(UOS_AUDIO_BUF_SAMPLES+mix_buf)
    cpi  ZL,lo8(UOS_AUDIO_BUF_SAMPLES+mix_buf)
    cpc  ZH,r16
    ldi  r16,lo8(mix_buf)
    ldi  r17,hi8(mix_buf)
    brlo .+2
    movw ZL,r16                             /* compare/wrap total => 28 */
    sts  mix_pos,ZL                         /* 2 */
    sts  mix_pos+1,ZH                       /* 2 = 32 */
    ldi  r16,1                              /* 1 */
    eor  r18,r16                            /* 1 */
    sts  uos_audio_half_phase,r18           /* 2 = 36 */
    .rept 14                               /* 14 = 50 */
        nop
    .endr
    pop  ZH                                 /* 2 */
    pop  r18                                /* 2 */
    pop  r17                                /* 2 */
    pop  r16                                /* 2 = 58 */
    ret                                     /* 4 = 62 */

.macro UOS_PAD CYCLES
    .if (\CYCLES) >= 3
        ldi r19,((\CYCLES)/3)
1:      dec r19
        brne 1b
    .endif
    .rept ((\CYCLES)%3)
        nop
    .endr
.endm

/* 20-cycle inlined sample consume. SRAM + OCR2A only. */
.macro UOS_PCM_OUTPUT_20
    lds ZL,mix_pos
    lds ZH,mix_pos+1
    ld  r16,Z+
    nop
    sts _SFR_MEM_ADDR(OCR2A),r16
    ldi r16,hi8(UOS_AUDIO_BUF_SAMPLES+mix_buf)
    cpi ZL,lo8(UOS_AUDIO_BUF_SAMPLES+mix_buf)
    cpc ZH,r16
    ldi r16,lo8(mix_buf)
    ldi r17,hi8(mix_buf)
    brlo .+2
    movw ZL,r16
    sts mix_pos,ZL
    sts mix_pos+1,ZH
.endm

/* First 75 clocks of framebuffer pre-arm. On active-video HSync this opens
 * SRAM and transmits READ + A23 + A15 + A7, ending after fourteen additional
 * clocks. The RJMP and following SBI provide enough remaining separation
 * before the first dummy byte is launched. In blanking, the same 75 clocks
 * are pure padding and SPI remains completely untouched.
 *
 * At exit r16 bit0 is 1 on the active path (r16 contains 0x03) and 0 on the
 * blanking path. The post-edge tail uses that fact without another SRAM load.
 */
.macro UZEOS_FB_PREARM_HEAD_75
    lds  r16,uzos_video_prearm_enable       /* 2 */
    tst  r16                                /* 1 */
    breq  90f                               /* 1 active / 2 blank */

    cbi  SPIRAM_CS_IO,SPIRAM_CS_BIT         /* 2 */
    ldi  r16,0x03                           /* 1 */
    out  SPDR_IO,r16                        /* 1: READ */
    UOS_PAD 17                              /* 18 clocks out->out (real ATmega644 WCOL safe) */
    out  SPDR_IO,r24                        /* A23:A16 */
    UOS_PAD 17                              /* 18 clocks out->out */
    out  SPDR_IO,r23                        /* A15:A8 */
    UOS_PAD 17                              /* 18 clocks out->out */
    out  SPDR_IO,r22                        /* A7:A0 */
    UOS_PAD 11                              /* +2 rjmp +2 sbi +2 sbrs = 18 clocks to dummy */
    rjmp 91f                                /* active total = 75 */
90:
    UOS_PAD 70                              /* blank total = 75 */
91:
.endm

/* Common restore/return: 17 clocks. */
.macro UOS_RETURN_17
    clr r1
    pop r21
    pop r20
    pop r19
    pop r18
    pop r17
    pop r16
    ret
.endm

/* Normal HSync phase: 167 clocks from update_sound entry through RET.
 *
 * The phase table / dispatch remains so the entry timing relative to the
 * kernel hsync_pulse CBI stays identical to the validated pass-6 edge. */
uzos_buffered_phase:
    UOS_PCM_OUTPUT_20                       /* 20 */
    UZEOS_FB_PREARM_HEAD_75                 /* 75 => 95 pre-edge */
    sbi  SYNC_IO,SYNC_PIN                   /* 2, edge unchanged */

    /* r16 bit0 distinguishes active pre-arm from blanking. Active path:
     * selector 2 + OUT 1 + wait16 + IN 1 + OUT 1 = 21 clocks.
     * Blanking: selector 3 + pad18 = 21 clocks. Duplicate the epilogue so
     * neither side needs a joining branch. */
    sbrs r16,0                              /* active 2 / blank 1 */
    rjmp .Luzos_buffered_blank              /* blank +2 */
    out  SPDR_IO,r26                        /* clock framebuffer byte 0 */
    UOS_PAD 16
    in   r25,SPDR_IO                        /* byte 0 */
    out  SPDR_IO,r26                        /* launch byte 1 */
    UOS_RETURN_17

.Luzos_buffered_blank:
    UOS_PAD 18
    UOS_RETURN_17

uzos_phase_table:
    jmp uzos_buffered_phase
    jmp uzos_buffered_phase
    jmp uzos_buffered_phase
    jmp uzos_buffered_phase
    jmp uzos_buffered_phase
    jmp uzos_buffered_phase
    jmp uzos_buffered_phase
    jmp uzos_buffered_phase

update_sound:
    push r16
    push r17
    push r18
    push r19
    push r20
    push r21
    clr r1
    sbrc ZL,0
    rjmp .Lbuf_eq_path
    sbrs ZL,1
    rjmp .Lbuf_double_path

    in   r16,AUDIO_PHASE_IO
    inc  r16
    andi r16,15
    out  AUDIO_PHASE_IO,r16
    andi r16,7
#ifndef __clang__
    ldi  ZL,lo8(pm(uzos_phase_table))
    ldi  ZH,hi8(pm(uzos_phase_table))
#else
    ldi  ZL,lo8(uzos_phase_table)
    ldi  ZH,hi8(uzos_phase_table)
    lsr  ZH
    ror  ZL
#endif
    lsl  r16
    add  ZL,r16
    adc  ZH,r1
    ijmp

.Lbuf_eq_path:
.Lbuf_double_path:
    clr r1
    pop r21
    pop r20
    pop r19
    pop r18
    pop r17
    pop r16
    ret

