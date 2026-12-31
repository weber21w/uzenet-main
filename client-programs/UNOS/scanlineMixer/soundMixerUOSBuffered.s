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
#if UOS_COPROC && UZEOS_BPP == 2 && UZEOS_COLOR5
.extern uzos_uart_rx_ring
.extern uzos_uart_rx_wr
.extern uzos_uart_drain_21
#endif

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

/* Exact 24-cycle public buffered-sample helper (own section so --gc-sections drops if unused). */
.section .text.update_sound_buffer,"ax",@progbits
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

.section .text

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
#if UOS_COPROC && UZEOS_BPP == 2 && UZEOS_COLOR5
    /* Ultra-early constant-time 14-clk UART0 RX drain BEFORE pushes using scratch ZL/r0:
     * UDR0 read at TCNT1=116 (910 + 116 - 875 = 151 < 156 clks @ 3.636 Mbps -> 0 DOR0!). */
    lds  ZL,_SFR_MEM_ADDR(UCSR0A)           /* 2 -> 2 */
    sbrs ZL,RXC0                            /* 1 empty / 2 byte -> 3 / 4 */
    rjmp .Lusb2_no_rx                       /* 2 empty -> 5 */
    lds  r0,_SFR_MEM_ADDR(UDR0)             /* 2 -> 6 (TCNT1=116!) */
    push ZH                                 /* 2 -> 8 */
    lds  ZL,uzos_uart_rx_wr                 /* 2 -> 10 */
    ldi  ZH,hi8(uzos_uart_rx_ring)          /* 1 -> 11 */
    st   Z,r0                               /* 2 -> 13 */
    inc  ZL                                 /* 1 -> 14 */
    sts  uzos_uart_rx_wr,ZL                 /* 2 -> 16 */
.Lusb2_go:
    push r16                                /* 2 -> 18 */
    push r17                                /* 2 -> 20 */
    push r18                                /* 2 -> 22 (= 8 push + 14 drain exact!) */
#else
    push ZH                                 /* 2 */
    push r16                                /* 2 */
    push r17                                /* 2 */
    push r18                                /* 2 = 8 */
#endif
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
#if !(UOS_COPROC && UZEOS_BPP == 2 && UZEOS_COLOR5)
    .rept 14                               /* 14 = 50 */
        nop
    .endr
#endif
    pop  r18                                /* 2 */
    pop  r17                                /* 2 */
    pop  r16                                /* 2 */
    pop  ZH                                 /* 2 = 58 */
    ret                                     /* 4 = 62 exact */
#if UOS_COPROC && UZEOS_BPP == 2 && UZEOS_COLOR5
.Lusb2_no_rx:                               /* arrived at 5 */
    push ZH                                 /* 2 -> 7 */
    ldi  ZL,2                               /* 1 -> 8 */
1:  dec  ZL                                 /* 1 */
    brne 1b                                 /* 2*3 - 1 = 5 -> 13 */
    nop                                     /* 1 -> 14 */
    rjmp .Lusb2_go                          /* 2 -> 16 exact */
#endif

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
#if UOS_COPROC && UZEOS_BPP == 2 && UZEOS_COLOR5
    /* Drain #2 @ TCNT1=188 (+69), Drain #2b @ TCNT1=219 (+31), Drain #3 @ TCNT1=250 (+31)
     * -> guarantees 2-byte HW FIFO is 0/2 empty at TCNT1=250 (+48 clks margin to not_vsync!). */
    UOS_PAD 9                               /* 9 */
    call uzos_uart_drain_21                 /* 22 (4 call + 14 body + 4 ret) */
    UOS_PAD 9                               /* 9 */
    call uzos_uart_drain_21                 /* 22 */
    UOS_PAD 8                               /* 8 -> 70 exact */
#else
    UOS_PAD 70                              /* blank total = 75 */
#endif
91:
.endm

/* Common restore/return: 17 clocks. */
.macro UOS_RETURN_17
    clr r1
    pop r21
    pop r20
    pop r19
#if UOS_COPROC && UZEOS_BPP == 2 && UZEOS_COLOR5
    pop r16
    pop r18
    pop r17
#else
    pop r18
    pop r17
    pop r16
#endif
    ret
.endm

/* Normal HSync phase: 167 clocks from update_sound entry through RET. */
update_sound:
#if UOS_COPROC && UZEOS_BPP == 2 && UZEOS_COLOR5
    /* Ultra-early constant-time UART0 RX drain using scratch ZL/ZH BEFORE pushes:
     * UDR0 is read at TCNT1=119 (31 + 119 = 150 < 158 clks @ 3.58 Mbps -> DOR0=0!).
     * Total prologue through uzos_buffered_phase = 31 clocks exact on BOTH paths. */
    lds  ZL,_SFR_MEM_ADDR(UCSR0A)           /* 2 -> 2 */
    sbrs ZL,RXC0                            /* 1 empty / 2 byte -> 3 / 4 */
    rjmp .Lupd_no_rx                        /* 2 empty -> 5 */
    lds  ZH,_SFR_MEM_ADDR(UDR0)             /* 2 -> 6 (TCNT1=119!) */
    push r17                                /* 2 -> 8 */
    mov  r17,ZH                             /* 1 -> 9 */
    lds  ZL,uzos_uart_rx_wr                 /* 2 -> 11 */
    ldi  ZH,hi8(uzos_uart_rx_ring)          /* 1 -> 12 */
    st   Z,r17                              /* 2 -> 14 */
    inc  ZL                                 /* 1 -> 15 */
    sts  uzos_uart_rx_wr,ZL                 /* 2 -> 17 */
    push r18                                /* 2 -> 19 */
    nop                                     /* 1 -> 20 */
.Lupd_after_rx:
    push r16                                /* 2 -> 22 */
    push r19                                /* 2 -> 24 */
    push r20                                /* 2 -> 26 */
    push r21                                /* 2 -> 28 */
    clr  r1                                 /* 1 -> 29 */
    rjmp .                                  /* 2 -> 31 */
    nop                                     /* 1 -> 32 clocks total (136 cbi->sbi, 167 update_sound exact!) */
#else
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
uzos_phase_table:
    .rept 8
    nop
    rjmp uzos_buffered_phase
    .endr
#endif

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
#if UOS_COPROC && UZEOS_BPP == 2 && UZEOS_COLOR5
    /* Constant 16-clock post-SBI UART0 RX drain + 2 nop = 18 clocks exact! */
    lds  r17,_SFR_MEM_ADDR(UCSR0A)          /* 2 */
    sbrs r17,RXC0                           /* 1 (empty) / 2 (has byte) */
    rjmp .Luzos_bb_no                       /* 2 (empty -> 5) */
    lds  r18,_SFR_MEM_ADDR(UDR0)            /* 2 -> 6 */
    lds  ZL,uzos_uart_rx_wr                 /* 2 -> 8 */
    ldi  ZH,hi8(uzos_uart_rx_ring)          /* 1 -> 9 */
    st   Z,r18                              /* 2 -> 11 */
    inc  ZL                                 /* 1 -> 12 */
    sts  uzos_uart_rx_wr,ZL                 /* 2 -> 14 */
    rjmp .Luzos_bb_done                     /* 2 -> 16 exact */
.Luzos_bb_no:
    ldi  r19,3                              /* 1 -> 6 */
1:  dec  r19                                /* 1 */
    brne 1b                                 /* 2*2 + 1 = 5 -> 6+3+5 = 14 */
    nop                                     /* 1 -> 15 */
    nop                                     /* 1 -> 16 exact */
.Luzos_bb_done:
    nop                                     /* 1 -> 17 */
    nop                                     /* 1 -> 18 exact */
#else
    UOS_PAD 18
#endif
    UOS_RETURN_17

#if UOS_COPROC && UZEOS_BPP == 2 && UZEOS_COLOR5
.Lupd_no_rx:                                /* arrived at 5 */
    push r17                                /* 2 -> 7 */
    push r18                                /* 2 -> 9 */
    ldi  r17,3                              /* 1 -> 10 */
1:  dec  r17                                /* 1 */
    brne 1b                                 /* 3*3 - 1 = 8 -> 18 */
    rjmp .Lupd_after_rx                     /* 2 -> 20 exact! */
#endif

#if !(UOS_COPROC && UZEOS_BPP == 2 && UZEOS_COLOR5)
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
#endif

