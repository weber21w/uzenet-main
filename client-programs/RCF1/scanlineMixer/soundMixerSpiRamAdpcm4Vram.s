/*
 * MegaBomber experimental hybrid scanline ADPCM mixer.
 *
 *   music: compact 16-state 4-bit adaptive ADPCM, 2 samples/byte
 *   SFX/voice: 2-bit precedent scaling, 4 samples/byte
 *
 * One eight-scanline scheduler cycle consumes four music bytes and two aux
 * bytes. Three two-byte SPI transactions refill exactly that amount:
 *   phase 0/1  music bytes 0..1
 *   phase 2/3  SFX bytes 0..1
 *   phase 4/5  music bytes 2..3
 *   phase 6    segment pre-arm
 *   phase 7    quad/pair boundaries
 *
 * The music LUT is a compact 16-state adaptive table; the auxiliary LUT is
 * the exact minimized 2-bit precedent machine. Both decoders take 30 cycles, preserving the 60-cycle decode pair and the existing 224-cycle
 * normal-HSync contract used by the proven 2-bit mixer.
 */
#include <avr/io.h>
#include <defines.h>

#if AUDIO_OUT_HSYNC_CYCLES != 224
#error hybrid ADPCM4 mixer requires AUDIO_OUT_HSYNC_CYCLES=224
#endif
#if AUDIO_OUT_VSYNC_CYCLES != 62
#error hybrid ADPCM4 mixer requires AUDIO_OUT_VSYNC_CYCLES=62
#endif
#if SCROLLING != 0
#error hybrid ADPCM4 mixer owns GPIOR1/GPIOR2 and requires SCROLLING=0
#endif
.global update_sound_rcproam
.extern sound_enabled
.extern spiram_adpcm_spi_fetch0
.extern spiram_adpcm_spi_fetch1
.extern spiram_adpcm4_music_lut
.extern spiram_adpcm4_aux_lut

.extern spiram_adpcm_music_fifo
.extern spiram_adpcm_music_fifo_valid
.extern spiram_adpcm_music_pair_terminal
.extern spiram_adpcm_music_current_end
.extern spiram_adpcm_music_active
.extern spiram_adpcm_music_loop
.extern spiram_adpcm_music_volume
.extern spiram_adpcm_music_accumulator
.extern spiram_adpcm_music_adpcm_state
.extern spiram_adpcm_music_refill_pos
.extern spiram_adpcm_music_refill_pairs
.extern spiram_adpcm_music_stream_start
.extern spiram_adpcm_music_total_pairs
.extern spiram_adpcm_music_boundary_pending
.extern spiram_adpcm_music_half_valid
.extern spiram_adpcm_music_transition_pending

.extern spiram_adpcm_sfx_fifo
.extern spiram_adpcm_sfx_fifo_valid
.extern spiram_adpcm_sfx_pair_terminal
.extern spiram_adpcm_sfx_current_end
.extern spiram_adpcm_sfx_active
.extern spiram_adpcm_sfx_pending
.extern spiram_adpcm_sfx_volume
.extern spiram_adpcm_sfx_pending_volume
.extern spiram_adpcm_sfx_accumulator
.extern spiram_adpcm_sfx_adpcm_state
.extern spiram_adpcm_sfx_refill_pos
.extern spiram_adpcm_sfx_refill_pairs

.extern spiram_adpcm_spi_enabled
.extern spiram_adpcm_spi_transaction_open
.extern spiram_adpcm_spi_fetch_valid
.extern MbAdpcmVsyncService
.extern rcproam_vm_hot_rows
.extern rcproam_vm_scan_fine_x
#if UART
.extern uart_rx_buf
.extern uart_rx_head
.extern uart_tx_buf
.extern uart_tx_head
.extern uart_tx_tail
#endif

.equ SPIRAM_CS_IO,    _SFR_IO_ADDR(PORTA)
.equ SPIRAM_CS_BIT,   PA4
.equ SPDR_IO,         _SFR_IO_ADDR(SPDR)
.equ SYNC_IO,         _SFR_IO_ADDR(SYNC_PORT)
.equ MUSIC_PACKED_IO, _SFR_IO_ADDR(GPIOR0)
.equ SFX_PACKED_IO,   _SFR_IO_ADDR(GPIOR1)
.equ AUDIO_PHASE_IO,  _SFR_IO_ADDR(GPIOR2)

.section .text
/* --------------------------------------------------------------------- */
/* Exact 30-cycle decoders.                                               */
/* --------------------------------------------------------------------- */
.macro ADPCM4_MUSIC_HEAD
    in   r16, MUSIC_PACKED_IO
    mov  r17, r16
    andi r17, 15
    lsl  r17
    swap r16
    andi r16, 15
    out  MUSIC_PACKED_IO, r16
    lds  r18, spiram_adpcm_music_adpcm_state
    ldi  r19, 32
    mul  r18, r19
    movw ZL, r0
    clr  r1
    add  ZL, r17
    subi ZL, lo8(-(spiram_adpcm4_music_lut))
    sbci ZH, hi8(-(spiram_adpcm4_music_lut))
.endm
.macro ADPCM4_MUSIC_TAIL
    lpm  r0, Z+
    lpm  r18, Z
    sts  spiram_adpcm_music_adpcm_state, r18
    lds  r20, spiram_adpcm_music_accumulator
    add  r20, r0
    sts  spiram_adpcm_music_accumulator, r20
.endm
.macro ADPCM4_MUSIC_DECODE
    ADPCM4_MUSIC_HEAD
    ADPCM4_MUSIC_TAIL
.endm

.macro ADPCM2_AUX_HEAD
    in   r16, SFX_PACKED_IO
    mov  r17, r16
    andi r17, 3
    lsl  r17
    lsr  r16
    lsr  r16
    out  SFX_PACKED_IO, r16
    lds  r18, spiram_adpcm_sfx_adpcm_state
    ldi  r19, 8
    mul  r18, r19
    movw ZL, r0
    clr  r1
    add  ZL, r17
    subi ZL, lo8(-(spiram_adpcm4_aux_lut))
    sbci ZH, hi8(-(spiram_adpcm4_aux_lut))
.endm
.macro ADPCM2_AUX_TAIL
    lpm  r0, Z+
    lpm  r18, Z
    sts  spiram_adpcm_sfx_adpcm_state, r18
    lds  r21, spiram_adpcm_sfx_accumulator
    add  r21, r0
    sts  spiram_adpcm_sfx_accumulator, r21
.endm
.macro ADPCM2_AUX_DECODE
    ADPCM2_AUX_HEAD
    ADPCM2_AUX_TAIL
.endm
.macro ADPCM_DECODE_BOTH
    ADPCM4_MUSIC_DECODE
    ADPCM2_AUX_DECODE
.endm
.macro ADPCM_DECODE_BOTH_SHARED
    rcall adpcm4_decode_both_shared
.endm

.macro ADPCM_PAD CYCLES
    .if (\CYCLES) >= 3
        ldi r19,((\CYCLES)/3)
1:      dec r19
        brne 1b
    .endif
    .rept ((\CYCLES)%3)
        nop
    .endr
.endm

/* --------------------------------------------------------------------- */
/* Fixed-cycle UART service.  These are timing-compatible with the proven
 * 2-bit scanline backend: RX service is 26 cycles including RCALL, TX is
 * 30.  USART interrupts remain disabled; polling cannot jitter HSync. */
/* --------------------------------------------------------------------- */
.macro ADPCM_UART_RX
    rcall adpcm4_uart_rx_shared
.endm
.macro ADPCM_UART_TX
    rcall adpcm4_uart_tx_shared
.endm

/* --------------------------------------------------------------------- */
/* 37-cycle post-edge scaling/mix/output slot, unchanged from 2-bit EX.   */
/* --------------------------------------------------------------------- */
.macro ADPCM_RENDER_OUTPUT
    rcall adpcm4_render_output_shared
    nop
.endm

/* --------------------------------------------------------------------- */
/* Fixed 19-cycle transaction eligibility.                                */
/* --------------------------------------------------------------------- */
.macro MUSIC_FIRST_READY
    lds r16,spiram_adpcm_music_fifo_valid
    tst r16
    brne 10f
    lds r16,spiram_adpcm_music_refill_pairs
    lds r17,spiram_adpcm_music_refill_pairs+1
    or r16,r17
    breq 11f
    lds r16,spiram_adpcm_spi_enabled
    tst r16
    breq 12f
    ldi r16,1
    nop
    nop
    rjmp 13f
10: clr r16
    ADPCM_PAD 11
    rjmp 13f
11: clr r16
    ADPCM_PAD 5
    rjmp 13f
12: nop
    nop
    rjmp 13f
13:
.endm

.macro MUSIC_SECOND_READY
    lds r16,spiram_adpcm_music_half_valid
    tst r16
    breq 20f
    lds r16,spiram_adpcm_spi_enabled
    tst r16
    breq 21f
    ldi r16,1
    ADPCM_PAD 8
    rjmp 22f
20: clr r16
    ADPCM_PAD 11
    rjmp 22f
21: ADPCM_PAD 8
    rjmp 22f
22:
.endm

.macro SFX_READY
    lds r16,spiram_adpcm_sfx_active
    tst r16
    breq 30f
    lds r16,spiram_adpcm_sfx_refill_pairs
    lds r17,spiram_adpcm_sfx_refill_pairs+1
    or r16,r17
    breq 31f
    lds r16,spiram_adpcm_spi_enabled
    tst r16
    breq 32f
    ldi r16,1
    nop
    nop
    rjmp 33f
30: clr r16
    ADPCM_PAD 11
    rjmp 33f
31: clr r16
    ADPCM_PAD 5
    rjmp 33f
32: nop
    nop
    rjmp 33f
33:
.endm

/* --------------------------------------------------------------------- */
/* SPI seek/read bodies. Decode timing is unchanged: 30 + 30 cycles.      */
/* --------------------------------------------------------------------- */
.macro SEEK_ACTUAL POS
    cbi SPIRAM_CS_IO,SPIRAM_CS_BIT
    ldi r17,0x03
    out SPDR_IO,r17
    ADPCM4_MUSIC_HEAD
    lds r19,\POS+2
    out SPDR_IO,r19
    ADPCM4_MUSIC_TAIL
    ADPCM2_AUX_HEAD
    lds r19,\POS+1
    out SPDR_IO,r19
    ADPCM2_AUX_TAIL
    nop
    lds r19,\POS
    out SPDR_IO,r19
.endm
.macro SEEK_IDLE
    ADPCM_DECODE_BOTH_SHARED
    ADPCM_PAD 6
.endm
.macro ADVANCE_POS2 POS
    lds ZL,\POS
    lds ZH,\POS+1
    lds r16,\POS+2
    adiw ZL,2
    adc r16,r1
    sts \POS,ZL
    sts \POS+1,ZH
    sts \POS+2,r16
.endm
.macro READ_ACTUAL POS
    clr r16
    out SPDR_IO,r16
    ADPCM4_MUSIC_DECODE
    in r19,SPDR_IO
    sts spiram_adpcm_spi_fetch0,r19
    out SPDR_IO,r16
    ADPCM2_AUX_DECODE
    in r18,SPDR_IO
    sbi SPIRAM_CS_IO,SPIRAM_CS_BIT
    sts spiram_adpcm_spi_fetch1,r18
    ADVANCE_POS2 \POS
    .rept 5
    nop
    .endr
.endm
.macro READ_IDLE
    ADPCM_DECODE_BOTH_SHARED
    ADPCM_PAD 23
.endm

.macro SEEK_POST_OPEN
    ldi r16,1
    sts spiram_adpcm_spi_transaction_open,r16
    sts spiram_adpcm_spi_fetch_valid,r1
.endm
.macro SEEK_POST_CLOSED
    sts spiram_adpcm_spi_transaction_open,r1
    sts spiram_adpcm_spi_fetch_valid,r1
    nop
.endm
.macro READ_POST_VALID
    sts spiram_adpcm_spi_transaction_open,r1
    ldi r16,1
    sts spiram_adpcm_spi_fetch_valid,r16
.endm
.macro READ_POST_INVALID
    sts spiram_adpcm_spi_transaction_open,r1
    sts spiram_adpcm_spi_fetch_valid,r1
    nop
.endm


/* --------------------------------------------------------------------- */
/* R.C. Pro-Am SPI-VRAM arbitration.                                      */
/*                                                                         */
/* Pass-240 normally leaves a READ transaction open from seek phases       */
/* 0/2/4 into 1/3/5. SPI VRAM cannot coexist with that ownership model.    */
/* The new path finishes the two data bytes after the fixed HSYNC edge on  */
/* the same scanline, closes CS, and only then pre-arms the VRAM stream.    */
/* --------------------------------------------------------------------- */
.macro RCPROAM_FINISH_PAIR POS
    clr  r16
    out  SPDR_IO,r16
    ADPCM_PAD 16
    in   r19,SPDR_IO
    sts  spiram_adpcm_spi_fetch0,r19
    out  SPDR_IO,r16
    ADPCM_PAD 16
    in   r18,SPDR_IO
    sbi  SPIRAM_CS_IO,SPIRAM_CS_BIT
    sts  spiram_adpcm_spi_fetch1,r18
    ADVANCE_POS2 \POS
.endm

.macro RCPROAM_FINISH_PAIR_IDLE
    ADPCM_PAD 58
.endm

/* 91 cycles, matching READ_ACTUAL's pre-edge slot without touching SPI. */
.macro RCPROAM_STAGED_READ_PRE
    ADPCM_DECODE_BOTH_SHARED
    ADPCM_PAD 24
.endm

/* Start a 0x03 sequential read and launch the first VRAM data byte. The
 * renderer receives that byte from SPDR and immediately launches the next. */
.macro RCPROAM_VRAM_BEGIN
    brtc 97f
    cbi  SPIRAM_CS_IO,SPIRAM_CS_BIT
    ldi  r16,0x03
    out  SPDR_IO,r16              /* READ command; transfer overlaps post worker */
97:
.endm

.macro RCPROAM_VRAM_FINISH
    /* T clear is the ordinary MegaBomber ABI: no VRAM ownership. */
    brtc 98f

    /* Z = current 15-byte hot-row record.  The command launched by
     * RCPROAM_VRAM_BEGIN has had the whole 41-cycle post worker to finish. */
    movw ZL,r24

    /* Address bank byte. */
    ldd  r16,Z+11
    out  SPDR_IO,r16

    /* WAIT WINDOW 1: exactly 16 cycles while bank shifts.
     * Advance row bases/pointers by one pixel row, or on tile-y wrap load the
     * next source row's row-0 tile pointers and rewind bases by seven rows. */
    tst  r9                        /* 1 */
    breq .Lrv_wrap\@                 /* same 1 / wrap 2 */
    ldi  r20,8                     /* same-row prefix now 3 */
    add  r2,r20                    /* +1 */
    adc  r3,r1                     /* +1 */
    add  r4,r20                    /* +1 */
    adc  r5,r1                     /* +1 */
    add  r26,r20                   /* +1 */
    adc  r27,r1                    /* +1 */
    add  r14,r20                   /* +1 */
    adc  r15,r1                    /* +1 =11 */
    nop                            /* 12 */
    nop                            /* 13 */
    nop                            /* 14 */
    rjmp .Lrv_high\@                 /* +2 =16 */
.Lrv_wrap\@:
    ldi  r20,56                    /* branch prefix3 +1 =4 */
    sub  r2,r20                    /* +1 */
    sbc  r3,r1                     /* +1 */
    sub  r4,r20                    /* +1 */
    sbc  r5,r1                     /* +1 =8 */
    ldd  r26,Z+5                   /* +2 */
    ldd  r27,Z+6                   /* +2 */
    ldd  r14,Z+7                   /* +2 */
    ldd  r15,Z+8                   /* +2 =>16 */

.Lrv_high\@:
    ldd  r16,Z+10
    out  SPDR_IO,r16

    /* WAIT WINDOW 2: exactly 16 cycles while high address shifts.
     * Load current edge pixels and the first hot override state. */
    movw ZL,r6                     /* 1 */
    ld   r16,Z+                    /* 2 */
    ld   r17,Z+                    /* 2 */
    movw r6,ZL                     /* 1 =6 */
    movw ZL,r24                    /* 1 =7 */
    ldd  r18,Z+0                   /* 2 =9 */
    ldd  r12,Z+1                   /* 2 =11 */
    ldd  r13,Z+2                   /* 2 =13 */
    ldd  YL,Z+3                    /* 2 =15 */
    nop                            /* 1 =16 */

    ldd  r20,Z+9                   /* address low */
    out  SPDR_IO,r20

    /* WAIT WINDOW 3: exactly 16 cycles while low address shifts.
     * Finish row state, load the computed-return target, and advance the
     * persistent tile-y/hot-row pointer for the NEXT visible line. */
    ldd  YH,Z+4                    /* 2 */
    ldd  r10,Z+13                  /* 2 =4 */
    ldd  r11,Z+14                  /* 2 =6 */
    /* r23 is loaded in the aligned/fine dispatch path, freeing four cycles
     * here for the persistent tile-y/hot-row update. */
    ldi  r20,0x20                  /* 1 */
    add  r9,r20                    /* 1 */
    brcc .Lrv_no_row_advance\@       /* nonwrap taken2, wrap not1 */
    adiw r24,15                    /* wrap +2 */
    rjmp .Lrv_update_pad\@           /* +2 =>7 */
.Lrv_no_row_advance\@:
    nop                            /* +1 */
    rjmp .Lrv_update_pad\@           /* +2 =>7 */
.Lrv_update_pad\@:
    /* r8 is intentionally disposable in the fine-X suffix. Reloading it here
     * costs no scanline time: LDS(2)+NOP(1) replaces the old three NOPs. */
    lds  r8,rcproam_vm_scan_fine_x /* 14..15 */
    nop                            /* 16 */

.Lrv_launch\@:
    ldi  r20,0xff
    out  SPDR_IO,r20               /* source tile1 transfer in flight */
    clr  r1
    pop  r21                       /* custom ABI pushed only r21 */
    ret
98:
    clr  r1
    pop  r21
    pop  r20
    pop  r19
    pop  r18
    pop  r17
    pop  r16
    ret
.endm

/* --------------------------------------------------------------------- */
/* Post-edge fixed-time workers.                                          */
/* --------------------------------------------------------------------- */
/* 36 cycles after the common 5-cycle phase-0 transaction bookkeeping. */
.macro MUSIC_TRANSITION_POST
    lds r16,spiram_adpcm_music_transition_pending
    tst r16
    breq 40f
    lds r17,spiram_adpcm_music_pair_terminal
    sts spiram_adpcm_music_current_end,r17
    clr r16
    sts spiram_adpcm_music_transition_pending,r16
    ldi r16,1
    sts spiram_adpcm_music_boundary_pending,r16
    ADPCM_PAD 20
    rjmp 41f
40: ADPCM_UART_RX
    ADPCM_PAD 3
    rjmp 41f
41:
.endm

/* phase1: finish first music pair and advance to byte 1. Exactly 41. */
.macro MUSIC_FIRST_READ_POST ACTUAL
    .if \ACTUAL
        READ_POST_VALID                       /* 5 */
        lds r17,spiram_adpcm_music_fifo+1    /* 2 */
        out MUSIC_PACKED_IO,r17              /* 1 */
        lds r16,spiram_adpcm_spi_fetch0      /* 2 */
        sts spiram_adpcm_music_fifo,r16       /* 2 */
        lds r16,spiram_adpcm_spi_fetch1      /* 2 */
        sts spiram_adpcm_music_fifo+1,r16     /* 2 */
        ldi r16,1                             /* 1 */
        sts spiram_adpcm_music_half_valid,r16 /* 2 */
        sts spiram_adpcm_spi_fetch_valid,r1   /* 2 */
        ADPCM_PAD 20
    .else
        READ_POST_INVALID                     /* 5 */
        lds r17,spiram_adpcm_music_fifo+1
        out MUSIC_PACKED_IO,r17
        sts spiram_adpcm_music_half_valid,r1
        ADPCM_PAD 31
    .endif
.endm

/* phase3: advance music to byte2 and SFX to byte1, then commit next SFX pair. */
.macro SFX_READ_POST ACTUAL
    .if \ACTUAL
        READ_POST_VALID                       /* 5 */
        lds r17,spiram_adpcm_music_fifo+2
        out MUSIC_PACKED_IO,r17               /* +3 */
        lds r17,spiram_adpcm_sfx_fifo+1
        out SFX_PACKED_IO,r17                 /* +3 */
        lds r16,spiram_adpcm_spi_fetch0
        sts spiram_adpcm_sfx_fifo,r16
        lds r16,spiram_adpcm_spi_fetch1
        sts spiram_adpcm_sfx_fifo+1,r16       /* +8 */
        lds r16,spiram_adpcm_sfx_refill_pairs
        lds r17,spiram_adpcm_sfx_refill_pairs+1
        ldi r18,0
        cpi r16,1
        cpc r17,r1
        brne 50f
        ldi r18,1
50:     sts spiram_adpcm_sfx_pair_terminal,r18
        subi r16,1
        sbci r17,0
        sts spiram_adpcm_sfx_refill_pairs,r16
        sts spiram_adpcm_sfx_refill_pairs+1,r17
        ldi r16,1
        sts spiram_adpcm_sfx_fifo_valid,r16
        sts spiram_adpcm_spi_fetch_valid,r1   /* terminal/decrement block =22 */
    .else
        READ_POST_INVALID
        lds r17,spiram_adpcm_music_fifo+2
        out MUSIC_PACKED_IO,r17
        lds r17,spiram_adpcm_sfx_fifo+1
        out SFX_PACKED_IO,r17
        /* No SFX SPI commit this phase: spend the existing 30-cycle idle
         * slot draining one buffered TX byte. */
        ADPCM_UART_TX
    .endif
.endm

/* phase5: advance to music byte3 and finish/commit the next four-byte quad. */
.macro MUSIC_SECOND_READ_POST ACTUAL
    .if \ACTUAL
        READ_POST_VALID                       /* 5 */
        lds r17,spiram_adpcm_music_fifo+3
        out MUSIC_PACKED_IO,r17               /* +3 */
        lds r16,spiram_adpcm_spi_fetch0
        sts spiram_adpcm_music_fifo+2,r16
        lds r16,spiram_adpcm_spi_fetch1
        sts spiram_adpcm_music_fifo+3,r16     /* +8 */
        lds r16,spiram_adpcm_music_refill_pairs
        lds r17,spiram_adpcm_music_refill_pairs+1
        ldi r18,0
        cpi r16,1
        cpc r17,r1
        brne 60f
        ldi r18,1
60:     sts spiram_adpcm_music_pair_terminal,r18
        subi r16,1
        sbci r17,0
        sts spiram_adpcm_music_refill_pairs,r16
        sts spiram_adpcm_music_refill_pairs+1,r17
        ldi r16,1
        sts spiram_adpcm_music_fifo_valid,r16
        sts spiram_adpcm_spi_fetch_valid,r1
        sts spiram_adpcm_music_half_valid,r1
        nop
    .else
        READ_POST_INVALID
        lds r17,spiram_adpcm_music_fifo+3
        out MUSIC_PACKED_IO,r17
        sts spiram_adpcm_music_half_valid,r1
        ADPCM_PAD 31
    .endif
.endm

/* phase6 post: if the next quad is terminal, point the refill cursor at the
 * following pre-armed segment before that terminal quad begins. Exactly 41. */
.macro MUSIC_PREARM_POST
    lds r16,spiram_adpcm_music_fifo_valid
    tst r16
    breq 70f
    lds r16,spiram_adpcm_music_pair_terminal
    tst r16
    breq 71f
    lds r16,spiram_adpcm_music_loop
    tst r16
    breq 72f
    lds r17,spiram_adpcm_music_stream_start
    sts spiram_adpcm_music_refill_pos,r17
    lds r17,spiram_adpcm_music_stream_start+1
    sts spiram_adpcm_music_refill_pos+1,r17
    lds r17,spiram_adpcm_music_stream_start+2
    sts spiram_adpcm_music_refill_pos+2,r17
    lds r16,spiram_adpcm_music_total_pairs
    lds r17,spiram_adpcm_music_total_pairs+1
    sts spiram_adpcm_music_refill_pairs,r16
    sts spiram_adpcm_music_refill_pairs+1,r17
    ADPCM_PAD 7
    rjmp 73f
70: ADPCM_UART_TX
    ADPCM_PAD 4
    rjmp 73f
71: ADPCM_UART_TX
    rjmp 73f
72: ADPCM_PAD 26
    rjmp 73f
73:
.endm

/* phase7 pre-edge music quad boundary: exactly 28 cycles. */
.macro MUSIC_PHASE7_PRE
    lds r16,spiram_adpcm_music_active
    tst r16
    breq 80f
    lds r16,spiram_adpcm_music_current_end
    tst r16
    breq 81f
    lds r16,spiram_adpcm_music_loop
    tst r16
    breq 82f
    /* Segment transition. Each independently encoded segment starts from
       PCM center and adaptive state zero. There are no periodic state resets. */
    ldi r16,128
    sts spiram_adpcm_music_accumulator,r16
    sts spiram_adpcm_music_adpcm_state,r1
    nop
    lds r17,spiram_adpcm_music_fifo
    out MUSIC_PACKED_IO,r17
    sts spiram_adpcm_music_fifo_valid,r1
    ldi r16,1
    sts spiram_adpcm_music_transition_pending,r16
    rjmp 83f
81: lds r17,spiram_adpcm_music_fifo
    out MUSIC_PACKED_IO,r17
    sts spiram_adpcm_music_fifo_valid,r1
    lds r17,spiram_adpcm_music_pair_terminal
    sts spiram_adpcm_music_current_end,r17
    ADPCM_PAD 8
    rjmp 83f
82: clr r16
    sts spiram_adpcm_music_active,r16
    sts spiram_adpcm_music_volume,r16
    sts spiram_adpcm_music_current_end,r16
    sts spiram_adpcm_music_refill_pairs,r16
    sts spiram_adpcm_music_refill_pairs+1,r16
    out MUSIC_PACKED_IO,r16
    nop
    rjmp 83f
80: ADPCM_PAD 21
    rjmp 83f
83:
.endm

/* Periodic music-state resets were removed. Keep the former 13-cycle
 * post-edge slot as padding so HSync/audio timing is byte-for-byte unchanged. */
.macro MUSIC_PHASE7_PAD
    ADPCM_PAD 13
.endm

/* phase7 post-edge SFX pair boundary/activation plus the fixed 13-cycle
 * timing pad. Every expected path remains exactly 41 cycles. */
.macro SFX_PHASE7_POST
    lds r16,spiram_adpcm_sfx_active
    sbrs r16,0
    rjmp 90f
94: lds r16,spiram_adpcm_sfx_current_end
    tst r16
    breq 91f
    clr r16
    sts spiram_adpcm_sfx_active,r16
    sts spiram_adpcm_sfx_volume,r16
    sts spiram_adpcm_sfx_current_end,r16
    sts spiram_adpcm_sfx_refill_pairs,r16
    sts spiram_adpcm_sfx_refill_pairs+1,r16
    out SFX_PACKED_IO,r16
    ADPCM_PAD 6
    MUSIC_PHASE7_PAD
    rjmp 99f
91: lds r16,spiram_adpcm_sfx_fifo_valid
    sbrs r16,0
    rjmp 92f
    lds r17,spiram_adpcm_sfx_fifo
    out SFX_PACKED_IO,r17
    andi r16,0xfe
    sts spiram_adpcm_sfx_fifo_valid,r16
    lds r17,spiram_adpcm_sfx_pair_terminal
    sts spiram_adpcm_sfx_current_end,r17
    ADPCM_PAD 3
    MUSIC_PHASE7_PAD
    rjmp 99f
92: clr r17
    out SFX_PACKED_IO,r17
    sts spiram_adpcm_sfx_current_end,r17
    ADPCM_PAD 8
    MUSIC_PHASE7_PAD
    rjmp 99f
90: lds r16,spiram_adpcm_sfx_pending
    tst r16
    breq 93f
    /* trigger_aux() guarantees fifo_valid=0 while inactive and preloads
       current_end from pair_terminal, so activation does not need to reload
       either field here. */
    sts spiram_adpcm_sfx_pending,r1
    sts spiram_adpcm_sfx_adpcm_state,r1
    ldi r16,128
    sts spiram_adpcm_sfx_accumulator,r16
    ldi r16,1
    sts spiram_adpcm_sfx_active,r16
    lds r16,spiram_adpcm_sfx_pending_volume
    sts spiram_adpcm_sfx_volume,r16
    lds r17,spiram_adpcm_sfx_fifo
    out SFX_PACKED_IO,r17
    MUSIC_PHASE7_PAD
    rjmp 99f
93: ADPCM_PAD 18
    MUSIC_PHASE7_PAD
99:
.endm

.macro ADPCM_RETURN
    /* Every phase has the same row handoff. A tail jump saves the repeated
     * body without adding a stack frame; the raster porch pays its 2 clocks. */
    rjmp rcproam_vram_finish_shared
.endm


/* Pass221: three-way read phase. A READ may arrive here in either state:
 *   - transaction still OPEN (CS low) from a stock-ABI seek on the previous
 *     blank line, or
 *   - already finished and staged in fetch0/1 by the fused VRAM mixer.
 * Previously each mixer only understood its own convention, so the first
 * visible line streamed VRAM through a still-open audio READ (garbage row 0),
 * and the first blank line after the raster discarded a staged pair whose
 * refill_pos had already advanced (ADPCM desync). All paths reach the SYNC
 * edge at phase cycle 95:  open 5+88+RJMP, staged 8+87, idle 9+86. */
.macro READ_ACTUAL_TRIM POS
    clr r16
    out SPDR_IO,r16
    ADPCM4_MUSIC_DECODE
    in r19,SPDR_IO
    sts spiram_adpcm_spi_fetch0,r19
    out SPDR_IO,r16
    ADPCM2_AUX_DECODE
    in r18,SPDR_IO
    sbi SPIRAM_CS_IO,SPIRAM_CS_BIT
    sts spiram_adpcm_spi_fetch1,r18
    ADVANCE_POS2 \POS
    nop
    nop
.endm
.macro RCP_READ_PHASE POS, POST
    lds r16,spiram_adpcm_spi_transaction_open
    sbrc r16,0
    rjmp .Lrp_open\@
    lds r16,spiram_adpcm_spi_fetch_valid
    sbrs r16,0
    rjmp .Lrp_idle\@
    ADPCM_DECODE_BOTH_SHARED
    ADPCM_PAD 20
.Lrp_edge\@:
    sbi SYNC_IO,SYNC_PIN
    ADPCM_RENDER_OUTPUT
    RCPROAM_FINISH_PAIR_IDLE
    RCPROAM_VRAM_BEGIN
    \POST 1
    ADPCM_RETURN
.Lrp_open\@:
    READ_ACTUAL_TRIM \POS        /* 5 + 88 */
    rjmp .Lrp_edge\@             /* +2 = 95: shares the staged tail */
.Lrp_idle\@:
    ADPCM_DECODE_BOTH_SHARED
    ADPCM_PAD 19
    sbi SYNC_IO,SYNC_PIN
    ADPCM_RENDER_OUTPUT
    RCPROAM_FINISH_PAIR_IDLE
    RCPROAM_VRAM_BEGIN
    \POST 0
    ADPCM_RETURN
.endm

/* --------------------------------------------------------------------- */
/* Eight fixed phases; edge remains at phase cycle 95.                    */
/* --------------------------------------------------------------------- */
adpcm4_phase0:
    MUSIC_FIRST_READY
    sbrs r16,0
    rjmp .L4p0_idle
    SEEK_ACTUAL spiram_adpcm_music_refill_pos
    sbi SYNC_IO,SYNC_PIN
    ADPCM_RENDER_OUTPUT
    RCPROAM_FINISH_PAIR spiram_adpcm_music_refill_pos
    RCPROAM_VRAM_BEGIN
    READ_POST_VALID
    MUSIC_TRANSITION_POST
    ADPCM_RETURN
.L4p0_idle:
    SEEK_IDLE
    sbi SYNC_IO,SYNC_PIN
    ADPCM_RENDER_OUTPUT
    RCPROAM_FINISH_PAIR_IDLE
    RCPROAM_VRAM_BEGIN
    READ_POST_INVALID
    MUSIC_TRANSITION_POST
    ADPCM_RETURN

adpcm4_phase1:
    RCP_READ_PHASE spiram_adpcm_music_refill_pos, MUSIC_FIRST_READ_POST

adpcm4_phase2:
    SFX_READY
    sbrs r16,0
    rjmp .L4p2_idle
    SEEK_ACTUAL spiram_adpcm_sfx_refill_pos
    sbi SYNC_IO,SYNC_PIN
    ADPCM_RENDER_OUTPUT
    RCPROAM_FINISH_PAIR spiram_adpcm_sfx_refill_pos
    RCPROAM_VRAM_BEGIN
    READ_POST_VALID
    ADPCM_UART_RX
    ADPCM_PAD 10
    ADPCM_RETURN
.L4p2_idle:
    SEEK_IDLE
    sbi SYNC_IO,SYNC_PIN
    ADPCM_RENDER_OUTPUT
    RCPROAM_FINISH_PAIR_IDLE
    RCPROAM_VRAM_BEGIN
    READ_POST_INVALID
    ADPCM_UART_RX
    ADPCM_PAD 10
    ADPCM_RETURN

adpcm4_phase3:
    RCP_READ_PHASE spiram_adpcm_sfx_refill_pos, SFX_READ_POST

/* Pass221: shared RCALL helpers live mid-file so every phase stays within
 * RCALL range after the three-way read phases grew the mixer. */
adpcm4_decode_both_shared:
    ADPCM_DECODE_BOTH
    ret

#if UART
adpcm4_uart_rx_shared:
    lds r18,uart_rx_head
    mov ZL,r18
    ldi ZH,0
    subi ZL,lo8(-(uart_rx_buf))
    sbci ZH,hi8(-(uart_rx_buf))
    inc r18
    andi r18,(UART_RX_BUFFER_SIZE-1) /* wrap stored head, same cycle budget */
    lds r0,_SFR_MEM_ADDR(UCSR0A)
    sbrc r0,RXC0
    rjmp 90f
    ADPCM_PAD 5
    rjmp 91f
90:
    lds r0,_SFR_MEM_ADDR(UDR0)
    st Z,r0
    sts uart_rx_head,r18
91:
    ret

adpcm4_uart_tx_shared:
    lds r0,_SFR_MEM_ADDR(UCSR0A)
    lds r16,uart_tx_head
    lds r18,uart_tx_tail
    cp r16,r18
    sbrs r0,UDRE0
    rjmp 92f
    brne 93f
92:
    ADPCM_PAD 11
    rjmp 94f
93:
    mov ZL,r18
    ldi ZH,0
    subi ZL,lo8(-(uart_tx_buf))
    sbci ZH,hi8(-(uart_tx_buf))
    ld r0,Z
    sts _SFR_MEM_ADDR(UDR0),r0
    inc r18
    andi r18,(UART_TX_BUFFER_SIZE-1) /* wrap stored tail, same cycle budget */
    sts uart_tx_tail,r18
94:
    ret
#else
adpcm4_uart_rx_shared:
    ADPCM_PAD 19
    ret
adpcm4_uart_tx_shared:
    ADPCM_PAD 23
    ret
#endif


adpcm4_render_output_shared:
    lds  r18, spiram_adpcm_music_volume
    mul  r20, r18
    mov  r20, r1
    lsr  r18
    sub  r20, r18
    subi r20, 128
    lds  r18, spiram_adpcm_sfx_volume
    mul  r21, r18
    mov  r21, r1
    lsr  r18
    sub  r21, r18
    subi r21, 128
    clr  r1
    clr  r19
    add  r20, r21
    adc  r19, r1
    subi r20, 128
    sbci r19, 0
    tst  r19
    breq .L4_render_in_range
    ldi  r20,255
    sbrc r19,7
    clr  r20
.L4_render_store:
    sts _SFR_MEM_ADDR(OCR2A),r20
    ret
.L4_render_in_range:
    rjmp .L4_render_store

adpcm4_phase4:
    MUSIC_SECOND_READY
    sbrs r16,0
    rjmp .L4p4_idle
    SEEK_ACTUAL spiram_adpcm_music_refill_pos
    sbi SYNC_IO,SYNC_PIN
    ADPCM_RENDER_OUTPUT
    RCPROAM_FINISH_PAIR spiram_adpcm_music_refill_pos
    RCPROAM_VRAM_BEGIN
    READ_POST_VALID
    ADPCM_UART_RX
    ADPCM_PAD 10
    ADPCM_RETURN
.L4p4_idle:
    SEEK_IDLE
    sbi SYNC_IO,SYNC_PIN
    ADPCM_RENDER_OUTPUT
    RCPROAM_FINISH_PAIR_IDLE
    RCPROAM_VRAM_BEGIN
    READ_POST_INVALID
    ADPCM_UART_RX
    ADPCM_PAD 10
    ADPCM_RETURN

adpcm4_phase5:
    RCP_READ_PHASE spiram_adpcm_music_refill_pos, MUSIC_SECOND_READ_POST

adpcm4_phase6:
    ADPCM_DECODE_BOTH_SHARED
    ADPCM_UART_RX
    ADPCM_PAD 2
    sbi SYNC_IO,SYNC_PIN
    ADPCM_RENDER_OUTPUT
    RCPROAM_FINISH_PAIR_IDLE
    RCPROAM_VRAM_BEGIN
    MUSIC_PREARM_POST
    ADPCM_RETURN

adpcm4_phase7:
    ADPCM_DECODE_BOTH_SHARED
    MUSIC_PHASE7_PRE
    sbi SYNC_IO,SYNC_PIN
    ADPCM_RENDER_OUTPUT
    RCPROAM_FINISH_PAIR_IDLE
    RCPROAM_VRAM_BEGIN
    SFX_PHASE7_POST
    ADPCM_RETURN

rcproam_vram_finish_shared:
    RCPROAM_VRAM_FINISH

adpcm4_phase_table:
    jmp adpcm4_phase7
    jmp adpcm4_phase0
    jmp adpcm4_phase1
    jmp adpcm4_phase2
    jmp adpcm4_phase3
    jmp adpcm4_phase4
    jmp adpcm4_phase5
    jmp adpcm4_phase6

update_sound_rcproam:
    /* Private active-raster ABI. The stock kernel never calls this symbol. */
    set
    push r21
    clr r1
    /* Pass221: 9, not 8. The stock-ABI entry spends 13 clocks (six PUSH +
     * CLR) before SBRC; this private entry was one short, so every visible
     * HSync pulse was 135 clocks instead of the kernel's 136. */
    ADPCM_PAD 9

    sbrc ZL,0
    rjmp .L4_rcp_nonhsync
    sbrs ZL,1
    rjmp .L4_rcp_nonhsync
    in r16,AUDIO_PHASE_IO
    inc r16
    andi r16,15
    out AUDIO_PHASE_IO,r16
    andi r16,7
#ifndef __clang__
    ldi ZL,lo8(pm(adpcm4_phase_table))
    ldi ZH,hi8(pm(adpcm4_phase_table))
#else
    ldi ZL,lo8(adpcm4_phase_table)
    ldi ZH,hi8(adpcm4_phase_table)
    lsr ZH
    ror ZL
#endif
    lsl r16
    add ZL,r16
    adc ZH,r1
    ijmp

.L4_rcp_nonhsync:
    clr r1
    pop r21
    ret
