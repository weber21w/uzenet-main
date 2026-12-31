/*
 * MegaBomber experimental hybrid scanline ADPCM mixer.
 *
 *   music: compact 16-state 4-bit adaptive ADPCM, 2 samples/byte
 *   SFX/voice: 2-bit precedent scaling, 4 samples/byte
 *
 * One eight-scanline scheduler cycle consumes four music bytes and two aux
 * bytes. Three two-byte SRAM ring reads refill exactly that amount:
 *   phase 0/1  prepare/read music bytes 0..1
 *   phase 2/3  prepare/read SFX bytes 0..1
 *   phase 4/5  prepare/read music bytes 2..3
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
.global update_sound_buffer
.global update_sound_buffer_2
.global update_sound_buffer_fast
.global process_music
.global update_sound
.global MixSound
.global sound_enabled
.global spiram_adpcm_spi_fetch0
.global spiram_adpcm_spi_fetch1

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

.section .bss
sound_enabled: .space 1
spiram_adpcm_spi_fetch0: .space 1
spiram_adpcm_spi_fetch1: .space 1

.section .text
/* SPI-resident music descriptors are pre-armed by foreground AudioTick.
 * Interrupts must never access SPI while the compositor owns the bus. */
MixSound:
process_music:
    ret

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
adpcm4_decode_both_shared:
    ADPCM_DECODE_BOTH
    ret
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

.macro ADPCM_UART_RX
    rcall adpcm4_uart_rx_shared
.endm
.macro ADPCM_UART_TX
    rcall adpcm4_uart_tx_shared
.endm

/* --------------------------------------------------------------------- */
/* 37-cycle post-edge scaling/mix/output slot, unchanged from 2-bit EX.   */
/* --------------------------------------------------------------------- */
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
    /* The SRAM-ring backend has no seek transaction to overlap. Share the
     * decoder body: 67 cycles including RCALL/RET + 7 padding = the same 74. */
    ADPCM_DECODE_BOTH_SHARED
    ADPCM_PAD 7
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
    clr r1
    pop r21
    pop r20
    pop r19
    pop r18
    pop r17
    pop r16
    ret
.endm


/* Preserve the original phase scheduler and balanced dispatch. In this
 * fork, transaction_open is a pending SRAM fetch, not a physical CS state.
 * Foreground may leave a graphics SPI transaction open across this mixer. */
/* 28 cycles on valid and empty paths. Underrun flags are sticky.
 * The legacy transaction-open flag now represents a pending SRAM read.
 * No mixer instruction touches SPI; foreground owns the bus. */
.macro RING_FETCH NAME, MASK
    lds ZL,audio_\NAME\()_tail
    lds r16,audio_\NAME\()_head
    cp ZL,r16
    breq .Lempty\@
    mov r16,ZL
    subi r16,-2
    andi r16,\MASK
    sts audio_\NAME\()_tail,r16
    ldi ZH,0
    subi ZL,lo8(-(audio_\NAME\()_ring))
    sbci ZH,hi8(-(audio_\NAME\()_ring))
    ld r19,Z+
    ld r18,Z
    rjmp .Lfetched\@
.Lempty\@:
    lds r16,audio_\NAME\()_underruns
    ori r16,1
    sts audio_\NAME\()_underruns,r16
    clr r19
    clr r18
    ADPCM_PAD 6
.Lfetched\@:
    sts spiram_adpcm_spi_fetch0,r19
    sts spiram_adpcm_spi_fetch1,r18
    ADPCM_PAD 4
.endm
.macro READ_ACTUAL_TRIM POS
    ADPCM4_MUSIC_DECODE
    ADPCM2_AUX_DECODE
    .ifc \POS,spiram_adpcm_music_refill_pos
    RING_FETCH music,255
    .else
    RING_FETCH sfx,127
    .endif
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
    brts .+2                    /* serration: COMPB raises SYNC */
    sbi SYNC_IO,SYNC_PIN
    ADPCM_RENDER_OUTPUT
    \POST 1
    ADPCM_RETURN
.Lrp_open\@:
    READ_ACTUAL_TRIM \POS        /* 5 + 88 */
    rjmp .Lrp_edge\@             /* +2 = 95: shares the staged tail */
.Lrp_idle\@:
    ADPCM_DECODE_BOTH_SHARED
    ADPCM_PAD 19
    brts .+2                    /* serration: COMPB raises SYNC */
    sbi SYNC_IO,SYNC_PIN
    ADPCM_RENDER_OUTPUT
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
    brts .+2                    /* serration: COMPB raises SYNC */
    sbi SYNC_IO,SYNC_PIN
    ADPCM_RENDER_OUTPUT
    SEEK_POST_OPEN
    MUSIC_TRANSITION_POST
    ADPCM_RETURN
.L4p0_idle:
    SEEK_IDLE
    brts .+2                    /* serration: COMPB raises SYNC */
    sbi SYNC_IO,SYNC_PIN
    ADPCM_RENDER_OUTPUT
    SEEK_POST_CLOSED
    MUSIC_TRANSITION_POST
    ADPCM_RETURN

adpcm4_phase1:
    RCP_READ_PHASE spiram_adpcm_music_refill_pos, MUSIC_FIRST_READ_POST

adpcm4_phase2:
    SFX_READY
    sbrs r16,0
    rjmp .L4p2_idle
    SEEK_ACTUAL spiram_adpcm_sfx_refill_pos
    brts .+2                    /* serration: COMPB raises SYNC */
    sbi SYNC_IO,SYNC_PIN
    ADPCM_RENDER_OUTPUT
    SEEK_POST_OPEN
    ADPCM_UART_RX
    ADPCM_PAD 10
    ADPCM_RETURN
.L4p2_idle:
    SEEK_IDLE
    brts .+2                    /* serration: COMPB raises SYNC */
    sbi SYNC_IO,SYNC_PIN
    ADPCM_RENDER_OUTPUT
    SEEK_POST_CLOSED
    ADPCM_UART_RX
    ADPCM_PAD 10
    ADPCM_RETURN

adpcm4_phase3:
    RCP_READ_PHASE spiram_adpcm_sfx_refill_pos, SFX_READ_POST

adpcm4_phase4:
    MUSIC_SECOND_READY
    sbrs r16,0
    rjmp .L4p4_idle
    SEEK_ACTUAL spiram_adpcm_music_refill_pos
    brts .+2                    /* serration: COMPB raises SYNC */
    sbi SYNC_IO,SYNC_PIN
    ADPCM_RENDER_OUTPUT
    SEEK_POST_OPEN
    ADPCM_UART_RX
    ADPCM_PAD 10
    ADPCM_RETURN
.L4p4_idle:
    SEEK_IDLE
    brts .+2                    /* serration: COMPB raises SYNC */
    sbi SYNC_IO,SYNC_PIN
    ADPCM_RENDER_OUTPUT
    SEEK_POST_CLOSED
    ADPCM_UART_RX
    ADPCM_PAD 10
    ADPCM_RETURN

adpcm4_phase5:
    RCP_READ_PHASE spiram_adpcm_music_refill_pos, MUSIC_SECOND_READ_POST

adpcm4_phase6:
    ADPCM_DECODE_BOTH_SHARED
    ADPCM_UART_RX
    ADPCM_PAD 2
    brts .+2                    /* serration: COMPB raises SYNC */
    sbi SYNC_IO,SYNC_PIN
    ADPCM_RENDER_OUTPUT
    MUSIC_PREARM_POST
    ADPCM_RETURN

adpcm4_phase7:
    ADPCM_DECODE_BOTH_SHARED
    MUSIC_PHASE7_PRE
    brts .+2                    /* serration: COMPB raises SYNC */
    sbi SYNC_IO,SYNC_PIN
    ADPCM_RENDER_OUTPUT
    SFX_PHASE7_POST
    ADPCM_RETURN

adpcm4_phase_table:
    jmp adpcm4_phase7
    jmp adpcm4_phase0
    jmp adpcm4_phase1
    jmp adpcm4_phase2
    jmp adpcm4_phase3
    jmp adpcm4_phase4
    jmp adpcm4_phase5
    jmp adpcm4_phase6

update_sound:
    push r16
    push r17
    push r18
    push r19
    push r20
    push r21
    clr r1
    sbrc ZL,0
    rjmp .L4_eq_path
    /* T = serration. This BST replaces a two-cycle mode test; the BRTS before
     * each phase's SBI spends the cycle, so HSYNC timing is unchanged. */
    bst ZL,2
.Lvsync_sample:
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
.L4_eq_path:
    /* Pass221: stock-kernel VSYNC ABI. sync_pre_eq / sync_post_eq call
     * update_sound with ZL=1 on odd pulses and REQUIRE the mixer to raise
     * SYNC itself 68 clocks after the kernel's CBI (TCNT1=0xAC), exactly as
     * the stock inline/VSYNC mixers do. The original MegaBomber kernel raised
     * SYNC itself after a timing-only stub, so this path simply returned and
     * every odd equalizing pulse stayed low for 978 clocks: no valid vertical
     * sync, so the display never locked (black screen).
     * Entry is cycle 20 from the CALL; SBI must start at cycle 64. */
    ADPCM_PAD 44
    sbi SYNC_IO,SYNC_PIN
    /* The phase then runs as on any other line, so all 262 lines of a field
     * play one sample. Its own SBI finds SYNC already high. */
    clt
    rjmp .Lvsync_sample

#include "generated/spiram_adpcm4_music_lut.inc"
#include "generated/spiram_adpcm4_aux_lut.inc"

