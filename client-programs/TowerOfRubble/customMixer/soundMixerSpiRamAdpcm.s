/*
 * Generic four-byte SPI-RAM scanline ADPCM mixer.
 *
 * Persistent compressed buffering is exactly four bytes:
 *     spiram_adpcm_music_fifo[2] + spiram_adpcm_sfx_fifo[2]
 * GPIOR0/GPIOR1 hold the byte currently decoding; GPIOR2 is a 4-bit
 * scanline epoch whose low three bits are the 8-line scheduler phase.  prepare_ex_pcm.py pads every source to an 8-sample
 * boundary, so all compressed streams have an even byte count and every
 * refill is exactly two bytes.
 *
 * Scheduler:
 *   0 music seek + RX     4 SFX seek + RX
 *   1 music read2 + TX    5 SFX read2 + TX
 *   2 music commit + RX   6 SFX commit + RX
 *   3 byte boundaries     7 byte boundaries / deferred SFX start
 *
 * The normal-HSync path is fixed at its actual 224-cycle requirement:
 *  - constant dispatch reaches a phase at cycle 32 from update_sound entry
 *  - every phase reaches the HSync rising edge 95 cycles later
 *  - shared post-edge render/output slot is 37 cycles and state work has a 41-cycle phase budget
 *  - register restore/RET is 17 cycles
 * This gives 32 + 95 + 2 + 37 + 41 + 17 = 224 cycles.
 *
 * Rare defensive/error branches are kept small, but this source remains an
 * experimental timing path until it is verified with the user's avr-gcc
 * toolchain and on actual Uzebox hardware.
 */

#include <avr/io.h>
#include <defines.h>

#if AUDIO_OUT_HSYNC_CYCLES != 224
#error SPI-RAM ADPCM custom mixer requires AUDIO_OUT_HSYNC_CYCLES=224
#endif
#if AUDIO_OUT_VSYNC_CYCLES != 82
#error SPI-RAM ADPCM custom mixer requires AUDIO_OUT_VSYNC_CYCLES=82
#endif

.global update_sound_buffer
.global update_sound_buffer_2
.global update_sound_buffer_fast
.global process_music
.global update_sound
.global sound_enabled

.extern spiram_adpcm_music_fifo
.extern spiram_adpcm_music_fifo_valid
.extern spiram_adpcm_music_pair_terminal
.extern spiram_adpcm_music_current_end
.extern spiram_adpcm_music_loop_reset_pending
.extern spiram_adpcm_music_active
.extern spiram_adpcm_music_loop
.extern spiram_adpcm_music_volume
.extern spiram_adpcm_music_accumulator
.extern spiram_adpcm_music_adpcm_state
.extern spiram_adpcm_music_refill_pos
.extern spiram_adpcm_music_refill_pairs
.extern spiram_adpcm_music_stream_start
.extern spiram_adpcm_music_total_pairs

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
.extern spiram_adpcm_lut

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
.equ SPSR_IO,         _SFR_IO_ADDR(SPSR)
.equ SYNC_IO,         _SFR_IO_ADDR(SYNC_PORT)
.equ MUSIC_PACKED_IO, _SFR_IO_ADDR(GPIOR0)
.equ SFX_PACKED_IO,   _SFR_IO_ADDR(GPIOR1)
.equ AUDIO_PHASE_IO,  _SFR_IO_ADDR(GPIOR2)

.section .bss
sound_enabled:    .space 1
/* Transient transfer latches; these are not persistent elasticity. */
spiram_adpcm_spi_fetch0: .space 1
spiram_adpcm_spi_fetch1: .space 1

.section .text

process_music:
    ret

update_sound_buffer:
update_sound_buffer_2:
update_sound_buffer_fast:
    ret

/* ----------------------------------------------------------------------- */
/* ADPCM decode.                                                           */
/* ----------------------------------------------------------------------- */
/*
 * Exact compact LUT: each of the 195 reachable states owns eight bytes:
 *   delta0,next0, delta1,next1, delta2,next2, delta3,next3
 *
 * MUL retains the full 16-bit state*8 offset in r1:r0. code*2 cannot carry
 * from the low byte because every row begins on an 8-byte boundary and the
 * largest low-byte row offset is 248. The complete linked LUT base is then
 * added with the standard AVR SUBI/SBCI address idiom. One decoder remains
 * exactly 30 cycles, matching the proven page decoder's timing contract.
 */
.macro SPIRAM_ADPCM_DECODE_HEAD PACKIO, STATE
    in   r16, \PACKIO
    mov  r17, r16
    andi r17, 3
    lsl  r17
    lsr  r16
    lsr  r16
    out  \PACKIO, r16
    lds  r18, \STATE
    ldi  r19, 8
    mul  r18, r19
    movw ZL, r0
    clr  r1
    add  ZL, r17
    subi ZL, lo8(-(spiram_adpcm_lut))
    sbci ZH, hi8(-(spiram_adpcm_lut))
.endm

.macro SPIRAM_ADPCM_DECODE_TAIL STATE, ACC, OUT
    lpm  r0, Z+
    lpm  r18, Z
    sts  \STATE, r18
    lds  \OUT, \ACC
    add  \OUT, r0
    sts  \ACC, \OUT
.endm

.macro SPIRAM_ADPCM_DECODE PACKIO, STATE, ACC, OUT
    SPIRAM_ADPCM_DECODE_HEAD \PACKIO, \STATE
    SPIRAM_ADPCM_DECODE_TAIL \STATE, \ACC, \OUT
.endm

.macro SPIRAM_ADPCM_DECODE_BOTH
    SPIRAM_ADPCM_DECODE MUSIC_PACKED_IO, spiram_adpcm_music_adpcm_state, spiram_adpcm_music_accumulator, r20
    SPIRAM_ADPCM_DECODE SFX_PACKED_IO, spiram_adpcm_sfx_adpcm_state, spiram_adpcm_sfx_accumulator, r21
.endm

/* Shared form is 67 cycles including RCALL/RET. Use it wherever the former
 * inline 60-cycle pair was followed by at least seven padding cycles. */
spiram_adpcm_decode_both_shared:
    SPIRAM_ADPCM_DECODE_BOTH
    ret
.macro SPIRAM_ADPCM_DECODE_BOTH_SHARED
    rcall spiram_adpcm_decode_both_shared
.endm

/* Compact exact-cycle padding.  A DEC/BRNE loop costs exactly 3*N cycles
 * including the LDI and final non-taken branch; residual cycles are NOPs.
 * r19 is scratch throughout the mixer and is never live across padding. */
.macro SPIRAM_ADPCM_PAD CYCLES
    .if (\CYCLES) >= 3
        ldi  r19, ((\CYCLES) / 3)
1:
        dec  r19
        brne 1b
    .endif
    .rept ((\CYCLES) % 3)
        nop
    .endr
.endm

/* ----------------------------------------------------------------------- */
/* UART service. Shared fixed-time routines avoid six RX and three TX copies. */
/* ----------------------------------------------------------------------- */
#if UART
/* 23-cycle routine including RET; RCALL makes each service 26 cycles. */
spiram_adpcm_uart_rx_shared:
    ldi  ZL, lo8(uart_rx_buf)
    ldi  ZH, hi8(uart_rx_buf)
    lds  r18, uart_rx_head
    add  ZL, r18
    adc  ZH, r1
    inc  r18
    andi r18, (UART_RX_BUFFER_SIZE - 1)
    lds  r0, _SFR_MEM_ADDR(UCSR0A)
    sbrc r0, RXC0
    rjmp 90f
    SPIRAM_ADPCM_PAD 5
    rjmp 91f
90:
    lds  r0, _SFR_MEM_ADDR(UDR0)
    st   Z, r0
    sts  uart_rx_head, r18
91:
    ret

/* 27-cycle routine body including RET; RCALL makes each service 30 cycles. */
spiram_adpcm_uart_tx_shared:
    ldi  ZL, lo8(uart_tx_buf)
    ldi  ZH, hi8(uart_tx_buf)
    lds  r18, uart_tx_tail
    add  ZL, r18
    adc  ZH, r1
    lds  r0, _SFR_MEM_ADDR(UCSR0A)
    lds  r16, uart_tx_head
    cp   r16, r18
    sbrs r0, UDRE0
    rjmp 92f
    brne 93f
92:
    SPIRAM_ADPCM_PAD 7
    rjmp 94f
93:
    ld   r0, Z
    sts  _SFR_MEM_ADDR(UDR0), r0
    inc  r18
    andi r18, (UART_TX_BUFFER_SIZE - 1)
    sts  uart_tx_tail, r18
94:
    ret
#else
spiram_adpcm_uart_rx_shared:
    SPIRAM_ADPCM_PAD 19
    ret
spiram_adpcm_uart_tx_shared:
    SPIRAM_ADPCM_PAD 23
    ret
#endif

.macro SPIRAM_ADPCM_UART_RX
    rcall spiram_adpcm_uart_rx_shared
.endm
.macro SPIRAM_ADPCM_UART_TX
    rcall spiram_adpcm_uart_tx_shared
.endm

/* ----------------------------------------------------------------------- */
/* Common post-edge sample scale/mix/output.                               */
/* ----------------------------------------------------------------------- */
/* 29-cycle body, factored once. RCALL+RET make 36 cycles. The wrapper adds
 * one common NOP so every phase retains the original 37-cycle render/output
 * slot; the inline register restore/RET remains 17 cycles.
 *
 * The scaling is algebraically identical to the former implementation:
 *   high(sample*volume) + 128 - floor(volume/2)
 * and therefore preserves the old C mixer's result for Tower's 192/200
 * volumes while remaining fully variable-gain for other users. */
spiram_adpcm_render_output_shared:
    lds  r18, spiram_adpcm_music_volume       /* 2 */
    mul  r20, r18                             /* 2 */
    mov  r20, r1                              /* 1 */
    lsr  r18                                  /* 1 */
    sub  r20, r18                             /* 1 */
    subi r20, 128                             /* 1: add 128 modulo 256 */

    lds  r18, spiram_adpcm_sfx_volume         /* 2 */
    mul  r21, r18                             /* 2 */
    mov  r21, r1                              /* 1 */
    lsr  r18                                  /* 1 */
    sub  r21, r18                             /* 1 */
    subi r21, 128                             /* 1 */
    clr  r1                                   /* 1 */

    clr  r19                                  /* 1 */
    add  r20, r21                             /* 1 */
    adc  r19, r1                              /* 1 */
    subi r20, 128                             /* 1 */
    sbci r19, 0                               /* 1 */

    /* r19 is now 0 for in-range, 1 for positive overflow, or 0xff for
     * negative overflow. Clamp selection is five cycles on every path; the
     * following STS makes saturation+output exactly seven cycles. */
    tst  r19                                  /* 1 */
    breq .Lrender_in_range                    /* 1/2 */
    ldi  r20, 255                             /* 1 */
    sbrc r19, 7                               /* 1 or 2 */
    clr  r20                                  /* negative only */
.Lrender_store:
    sts  _SFR_MEM_ADDR(OCR2A), r20            /* 2 */
    ret                                       /* 4 */
.Lrender_in_range:
    rjmp .Lrender_store                       /* 2 */

.macro SPIRAM_ADPCM_RENDER_OUTPUT
    rcall spiram_adpcm_render_output_shared
    nop
.endm

/* ----------------------------------------------------------------------- */
/* Fixed 19-cycle refill eligibility tests. r16=1 yes, r16=0 no.           */
/* ----------------------------------------------------------------------- */
.macro SPIRAM_ADPCM_MUSIC_READY
    /* Refill-pair count is cleared by every explicit stop/reset, so active
     * need not be tested here. Keeping this to 19 cycles is what lets the
     * SPI address transfer overlap the decoder and still hit cycle 95. */
    lds  r16, spiram_adpcm_music_fifo_valid   /* 2 */
    tst  r16                           /* 3 */
    brne 10f                           /* empty path 4 */
    lds  r16, spiram_adpcm_music_refill_pairs /* 6 */
    lds  r17, spiram_adpcm_music_refill_pairs+1 /* 8 */
    or   r16, r17                      /* 9 */
    breq 11f                           /* nonzero path 10 */
    lds  r16, spiram_adpcm_spi_enabled        /* 12 */
    tst  r16                           /* 13 */
    breq 12f                           /* enabled path 14 */
    ldi  r16, 1                        /* 15 */
    nop                                /* 16 */
    nop                                /* 17 */
    rjmp 13f                           /* 19 */
10: /* valid queue: 5 -> 19 */
    clr  r16
    SPIRAM_ADPCM_PAD 11
    rjmp 13f
11: /* no refill pairs: 11 -> 19 */
    clr  r16
    .rept 5
    nop
    .endr
    rjmp 13f
12: /* SPI disabled: r16 already zero, 15 -> 19 */
    nop
    nop
    rjmp 13f
13:
.endm

.macro SPIRAM_ADPCM_SFX_READY
    lds  r16, spiram_adpcm_sfx_fifo_valid
    tst  r16
    brne 20f
    lds  r16, spiram_adpcm_sfx_refill_pairs
    lds  r17, spiram_adpcm_sfx_refill_pairs+1
    or   r16, r17
    breq 21f
    lds  r16, spiram_adpcm_spi_enabled
    tst  r16
    breq 22f
    ldi  r16, 1
    nop
    nop
    rjmp 23f
20:
    clr  r16
    SPIRAM_ADPCM_PAD 11
    rjmp 23f
21:
    clr  r16
    .rept 5
    nop
    .endr
    rjmp 23f
22:
    nop
    nop
    rjmp 23f
23:
.endm

/* ----------------------------------------------------------------------- */
/* Boundary helpers.                                                       */
/* ----------------------------------------------------------------------- */

/* SFX phase-3 boundary. RCALL + routine is exactly 28 cycles on every path. */
spiram_adpcm_sfx_phase3_shared:
    lds  r16, spiram_adpcm_sfx_active
    tst  r16
    breq .Ls3_inactive
    lds  r16, spiram_adpcm_sfx_fifo_valid
    sbrs r16, 1
    rjmp .Ls3_under
    lds  r17, spiram_adpcm_sfx_fifo+1
    out  SFX_PACKED_IO, r17
    andi r16, 0xfd
    sts  spiram_adpcm_sfx_fifo_valid, r16
    lds  r17, spiram_adpcm_sfx_pair_terminal
    sts  spiram_adpcm_sfx_current_end, r17
    SPIRAM_ADPCM_PAD 3
    ret
.Ls3_inactive:
    SPIRAM_ADPCM_PAD 16
    ret
.Ls3_under:
    clr  r17
    out  SFX_PACKED_IO, r17
    sts  spiram_adpcm_sfx_current_end, r17
    SPIRAM_ADPCM_PAD 8
    ret
.macro SPIRAM_ADPCM_SFX_PHASE3_PRE
    rcall spiram_adpcm_sfx_phase3_shared
.endm

/* Music phase-7 boundary. RCALL + routine is exactly 28 cycles on every path. */
spiram_adpcm_music_phase7_shared:
    lds  r16, spiram_adpcm_music_active
    tst  r16
    breq .Lm7_inactive
    lds  r16, spiram_adpcm_music_fifo_valid
    sbrs r16, 1
    rjmp .Lm7_under
    lds  r17, spiram_adpcm_music_fifo+1
    out  MUSIC_PACKED_IO, r17
    andi r16, 0xfd
    sts  spiram_adpcm_music_fifo_valid, r16
    lds  r17, spiram_adpcm_music_pair_terminal
    sts  spiram_adpcm_music_current_end, r17
    SPIRAM_ADPCM_PAD 3
    ret
.Lm7_inactive:
    SPIRAM_ADPCM_PAD 16
    ret
.Lm7_under:
    clr  r17
    out  MUSIC_PACKED_IO, r17
    sts  spiram_adpcm_music_current_end, r17
    SPIRAM_ADPCM_PAD 8
    ret
.macro SPIRAM_ADPCM_MUSIC_PHASE7_PRE
    rcall spiram_adpcm_music_phase7_shared
.endm

/* Music phase-3 boundary. Exactly 41 cycles for expected paths. */
.macro SPIRAM_ADPCM_MUSIC_PHASE3_POST
    lds  r16, spiram_adpcm_music_active
    tst  r16
    brne 49f
    rjmp 50f
49:
    lds  r16, spiram_adpcm_music_current_end
    tst  r16
    breq 51f

    /* Terminal current byte just finished. Non-looping music stops here. */
    lds  r16, spiram_adpcm_music_loop
    tst  r16
    brne 57f
    rjmp 52f

57: /* Loop terminal: reset decoder and immediately load loop slot 0. */
    clr  r16
    sts  spiram_adpcm_music_adpcm_state, r16
    sts  spiram_adpcm_music_current_end, r16
    ldi  r16, 128
    sts  spiram_adpcm_music_accumulator, r16
    lds  r16, spiram_adpcm_music_fifo_valid
    sbrs r16, 0
    rjmp 58f
    lds  r17, spiram_adpcm_music_fifo
    out  MUSIC_PACKED_IO, r17
    andi r16, 0xfe
    sts  spiram_adpcm_music_fifo_valid, r16
    SPIRAM_ADPCM_PAD 7
    rjmp 59f
58: /* Defensive loop-boundary underflow; rare/error path may be shorter. */
    clr  r17
    out  MUSIC_PACKED_IO, r17
    SPIRAM_ADPCM_PAD 10
    rjmp 59f

51: /* Normal current byte: 9 cycles to here. */
    lds  r16, spiram_adpcm_music_fifo_valid
    sbrs r16, 0
    rjmp 54f
    lds  r17, spiram_adpcm_music_fifo
    out  MUSIC_PACKED_IO, r17
    andi r16, 0xfe
    sts  spiram_adpcm_music_fifo_valid, r16
    clr  r17
    sts  spiram_adpcm_music_current_end, r17
    /* When this is the final pair of a loop, phases 4/5 rewind the SPI
     * cursor/pair count while slot 0 and then slot 1 are still playing. */
    lds  r17, spiram_adpcm_music_pair_terminal
    lds  r18, spiram_adpcm_music_loop
    and  r17, r18
    sts  spiram_adpcm_music_loop_reset_pending, r17
    lds  r16, spiram_adpcm_music_loop_reset_pending
    tst  r16
    breq 55f
    .rept 3
    nop
    .endr
    rjmp 56f
55:
    .rept 4
    nop
    .endr
56:
    rjmp 59f

50: /* inactive: 6 -> 41 including final jump */
    SPIRAM_ADPCM_PAD 33
    rjmp 59f
52: /* non-loop terminal stop: 14 -> 41 including final jump */
    clr  r16
    sts  spiram_adpcm_music_active, r16
    sts  spiram_adpcm_music_volume, r16
    sts  spiram_adpcm_music_current_end, r16
    sts  spiram_adpcm_music_refill_pairs, r16
    sts  spiram_adpcm_music_refill_pairs+1, r16
    out  MUSIC_PACKED_IO, r16
    SPIRAM_ADPCM_PAD 12
    rjmp 59f
54: /* normal underflow enters at cycle 14; defensive but held to 41. */
    clr  r17
    out  MUSIC_PACKED_IO, r17
    sts  spiram_adpcm_music_current_end, r17
    SPIRAM_ADPCM_PAD 10
    SPIRAM_ADPCM_PAD 12
59:
.endm

/* SFX phase-7 boundary / activation. Exactly 41 cycles on expected paths. */
.macro SPIRAM_ADPCM_SFX_PHASE7_POST
    lds  r16, spiram_adpcm_sfx_active
    tst  r16
    brne 64f
    rjmp 60f
64:
    lds  r16, spiram_adpcm_sfx_current_end
    tst  r16
    breq 61f
    /* Terminal current SFX byte finished. */
    clr  r16
    sts  spiram_adpcm_sfx_active, r16
    sts  spiram_adpcm_sfx_volume, r16
    sts  spiram_adpcm_sfx_current_end, r16
    sts  spiram_adpcm_sfx_refill_pairs, r16
    sts  spiram_adpcm_sfx_refill_pairs+1, r16
    out  SFX_PACKED_IO, r16
    SPIRAM_ADPCM_PAD 18
    rjmp 69f
61: /* Active, nonterminal: load slot 0. */
    lds  r16, spiram_adpcm_sfx_fifo_valid
    sbrs r16, 0
    rjmp 62f
    lds  r17, spiram_adpcm_sfx_fifo
    out  SFX_PACKED_IO, r17
    andi r16, 0xfe
    sts  spiram_adpcm_sfx_fifo_valid, r16
    clr  r17
    sts  spiram_adpcm_sfx_current_end, r17
    SPIRAM_ADPCM_PAD 16
    rjmp 69f
62: /* Active underflow. */
    clr  r17
    out  SFX_PACKED_IO, r17
    sts  spiram_adpcm_sfx_current_end, r17
    SPIRAM_ADPCM_PAD 10
    SPIRAM_ADPCM_PAD 10
    rjmp 69f
60: /* Inactive: maybe activate the C-prefilled pending SFX. */
    lds  r16, spiram_adpcm_sfx_pending
    tst  r16
    breq 63f
    clr  r16
    sts  spiram_adpcm_sfx_pending, r16
    sts  spiram_adpcm_sfx_adpcm_state, r16
    sts  spiram_adpcm_sfx_current_end, r16
    ldi  r16, 128
    sts  spiram_adpcm_sfx_accumulator, r16
    ldi  r16, 1
    sts  spiram_adpcm_sfx_active, r16
    lds  r16, spiram_adpcm_sfx_pending_volume
    sts  spiram_adpcm_sfx_volume, r16
    lds  r17, spiram_adpcm_sfx_fifo
    out  SFX_PACKED_IO, r17
    lds  r16, spiram_adpcm_sfx_fifo_valid
    andi r16, 0xfe
    sts  spiram_adpcm_sfx_fifo_valid, r16
    .rept 4
    nop
    .endr
    rjmp 69f
63: /* inactive + no pending: 11 -> 41 */
    SPIRAM_ADPCM_PAD 30
69:
.endm

/* Phase-4 first byte of music loop cursor reset: exactly 10 cycles. */
.macro SPIRAM_ADPCM_LOOP_RESET_POS
    lds  r16, spiram_adpcm_music_loop_reset_pending
    tst  r16
    breq 70f
    lds  r17, spiram_adpcm_music_stream_start
    sts  spiram_adpcm_music_refill_pos, r17
    rjmp 71f
70:
    SPIRAM_ADPCM_PAD 5
71:
.endm

/* Phase-5 remainder: finish the 24-bit cursor rewind and restore pair count,
 * or service TX. Exactly 35 cycles. */
.macro SPIRAM_ADPCM_LOOP_RESET_PAIRS_OR_TX
    lds  r16, spiram_adpcm_music_loop_reset_pending
    tst  r16
    breq 80f
    lds  r17, spiram_adpcm_music_stream_start+1
    sts  spiram_adpcm_music_refill_pos+1, r17
    lds  r17, spiram_adpcm_music_stream_start+2
    sts  spiram_adpcm_music_refill_pos+2, r17
    lds  r16, spiram_adpcm_music_total_pairs
    lds  r17, spiram_adpcm_music_total_pairs+1
    sts  spiram_adpcm_music_refill_pairs, r16
    sts  spiram_adpcm_music_refill_pairs+1, r17
    clr  r16
    sts  spiram_adpcm_music_loop_reset_pending, r16
    SPIRAM_ADPCM_PAD 10
    rjmp 81f
80:
    SPIRAM_ADPCM_UART_TX
81:
.endm

/* ----------------------------------------------------------------------- */
/* Pair commit: fixed 41-cycle phase worker.                               */
/* ----------------------------------------------------------------------- */
.macro SPIRAM_ADPCM_COMMIT_PAIR FIFO, VALID, TERMINAL, PAIRS
    lds  r16, spiram_adpcm_spi_fetch_valid
    tst  r16
    breq 90f
    lds  r16, spiram_adpcm_spi_fetch0
    sts  \FIFO, r16
    lds  r16, spiram_adpcm_spi_fetch1
    sts  \FIFO+1, r16
    ldi  r16, 3
    sts  \VALID, r16
    lds  r16, \PAIRS
    lds  r17, \PAIRS+1
    ldi  r18, 0
    cpi  r16, 1
    cpc  r17, r1
    brne 91f
    ldi  r18, 1
91:
    sts  \TERMINAL, r18
    subi r16, 1
    sbci r17, 0
    sts  \PAIRS, r16
    sts  \PAIRS+1, r17
    clr  r16
    sts  spiram_adpcm_spi_fetch_valid, r16
    .rept 4
    nop
    .endr
    rjmp 92f
90:
    SPIRAM_ADPCM_PAD 36
92:
.endm

/* ----------------------------------------------------------------------- */
/* Seek/read phase bodies.                                                 */
/* ----------------------------------------------------------------------- */

/* Actual seek body after a 19-cycle READY macro + tst/breq: reaches edge. */
.macro SPIRAM_ADPCM_SEEK_ACTUAL POS
    cbi  SPIRAM_CS_IO, SPIRAM_CS_BIT
    ldi  r17, 0x03
    out  SPDR_IO, r17

    SPIRAM_ADPCM_DECODE_HEAD MUSIC_PACKED_IO, spiram_adpcm_music_adpcm_state
    lds  r19, \POS+2
    out  SPDR_IO, r19
    SPIRAM_ADPCM_DECODE_TAIL spiram_adpcm_music_adpcm_state, spiram_adpcm_music_accumulator, r20

    SPIRAM_ADPCM_DECODE_HEAD SFX_PACKED_IO, spiram_adpcm_sfx_adpcm_state
    lds  r19, \POS+1
    out  SPDR_IO, r19
    SPIRAM_ADPCM_DECODE_TAIL spiram_adpcm_sfx_adpcm_state, spiram_adpcm_sfx_accumulator, r21

    /* Tail + this nop provide the 16-cycle A1->A0 transfer gap. */
    nop
    lds  r19, \POS
    out  SPDR_IO, r19
.endm

/* No-seek body starts one cycle later (taken BREQ), so 60+13 = 73. */
.macro SPIRAM_ADPCM_SEEK_IDLE
    SPIRAM_ADPCM_DECODE_BOTH_SHARED
    SPIRAM_ADPCM_PAD 6
.endm

/* Advance a 24-bit SPI address by two; fixed 15 cycles. */
.macro SPIRAM_ADPCM_ADVANCE_POS2 POS
    lds  ZL, \POS
    lds  ZH, \POS+1
    lds  r16, \POS+2
    adiw ZL, 2
    adc  r16, r1
    sts  \POS, ZL
    sts  \POS+1, ZH
    sts  \POS+2, r16
.endm

/* Actual read path is 95 cycles from phase entry to edge. */
.macro SPIRAM_ADPCM_READ_ACTUAL POS
    clr  r16
    out  SPDR_IO, r16
    SPIRAM_ADPCM_DECODE MUSIC_PACKED_IO, spiram_adpcm_music_adpcm_state, spiram_adpcm_music_accumulator, r20
    in   r19, SPDR_IO
    out  SPDR_IO, r16
    SPIRAM_ADPCM_DECODE SFX_PACKED_IO, spiram_adpcm_sfx_adpcm_state, spiram_adpcm_sfx_accumulator, r21
    in   r18, SPDR_IO
    sbi  SPIRAM_CS_IO, SPIRAM_CS_BIT
    sts  spiram_adpcm_spi_fetch0, r19
    sts  spiram_adpcm_spi_fetch1, r18
    SPIRAM_ADPCM_ADVANCE_POS2 \POS
    .rept 5
    nop
    .endr
.endm

/* No-read path: transaction check consumed 5 cycles, then 60+30 = 95. */
.macro SPIRAM_ADPCM_READ_IDLE
    SPIRAM_ADPCM_DECODE_BOTH_SHARED
    SPIRAM_ADPCM_PAD 23
.endm

/* Fixed 5-cycle transaction/fetch-valid bookkeeping; r1 is guaranteed zero. */
.macro SPIRAM_ADPCM_SEEK_POST_OPEN
    ldi  r16, 1
    sts  spiram_adpcm_spi_transaction_open, r16
    sts  spiram_adpcm_spi_fetch_valid, r1
.endm
.macro SPIRAM_ADPCM_SEEK_POST_CLOSED
    sts  spiram_adpcm_spi_transaction_open, r1
    sts  spiram_adpcm_spi_fetch_valid, r1
    nop
.endm
.macro SPIRAM_ADPCM_READ_POST_VALID
    sts  spiram_adpcm_spi_transaction_open, r1
    ldi  r16, 1
    sts  spiram_adpcm_spi_fetch_valid, r16
.endm
.macro SPIRAM_ADPCM_READ_POST_INVALID
    sts  spiram_adpcm_spi_transaction_open, r1
    sts  spiram_adpcm_spi_fetch_valid, r1
    nop
.endm

.macro SPIRAM_ADPCM_RETURN
#if defined(SPIRAM_ADPCM_FIXED_MUSIC_VOLUME) && defined(SPIRAM_ADPCM_FIXED_SFX_VOLUME)
    rjmp spiram_adpcm_return_common
#else
    clr  r1
    pop  r21
    pop  r20
    pop  r19
    pop  r18
    pop  r17
    pop  r16
    ret
#endif
.endm

/* ----------------------------------------------------------------------- */
/* Phase implementations. Each reaches SBI at phase cycle 95.              */
/* ----------------------------------------------------------------------- */

spiram_adpcm_phase0:
    SPIRAM_ADPCM_MUSIC_READY                 /* 19 */
    sbrs r16, 0                       /* actual +2, idle +1 */
    rjmp .Lp0_idle                    /* idle +2: actual 21, idle 22 */
    SPIRAM_ADPCM_SEEK_ACTUAL spiram_adpcm_music_refill_pos /* +74 => 95 */
    sbi  SYNC_IO, SYNC_PIN
    SPIRAM_ADPCM_RENDER_OUTPUT
    SPIRAM_ADPCM_SEEK_POST_OPEN              /* 5 */
    SPIRAM_ADPCM_UART_RX                     /* 26 */
    SPIRAM_ADPCM_PAD 10              /* worker = 41 */
    SPIRAM_ADPCM_RETURN
.Lp0_idle:
    SPIRAM_ADPCM_SEEK_IDLE                   /* 73 => 95 */
    sbi  SYNC_IO, SYNC_PIN
    SPIRAM_ADPCM_RENDER_OUTPUT
    SPIRAM_ADPCM_SEEK_POST_CLOSED            /* 5 */
    SPIRAM_ADPCM_UART_RX                     /* 26 */
    SPIRAM_ADPCM_PAD 10
    SPIRAM_ADPCM_RETURN

spiram_adpcm_phase1:
    lds  r16, spiram_adpcm_spi_transaction_open
    sbrs r16, 0                       /* actual 4, idle 3 */
    rjmp .Lp1_idle                    /* idle 5 */
    SPIRAM_ADPCM_READ_ACTUAL spiram_adpcm_music_refill_pos /* +91 => 95 */
    sbi  SYNC_IO, SYNC_PIN
    SPIRAM_ADPCM_RENDER_OUTPUT
    SPIRAM_ADPCM_READ_POST_VALID             /* 5 */
    SPIRAM_ADPCM_UART_TX                     /* 30 */
    SPIRAM_ADPCM_PAD 6               /* worker = 41 */
    SPIRAM_ADPCM_RETURN
.Lp1_idle:
    SPIRAM_ADPCM_READ_IDLE                   /* +90 => 95 */
    sbi  SYNC_IO, SYNC_PIN
    SPIRAM_ADPCM_RENDER_OUTPUT
    SPIRAM_ADPCM_READ_POST_INVALID
    SPIRAM_ADPCM_UART_TX
    SPIRAM_ADPCM_PAD 6
    SPIRAM_ADPCM_RETURN

spiram_adpcm_phase2:
    SPIRAM_ADPCM_DECODE_BOTH_SHARED          /* 67 */
    SPIRAM_ADPCM_UART_RX                     /* 26 */
    nop
    nop
    sbi  SYNC_IO, SYNC_PIN
    SPIRAM_ADPCM_RENDER_OUTPUT
    SPIRAM_ADPCM_COMMIT_PAIR spiram_adpcm_music_fifo, spiram_adpcm_music_fifo_valid, spiram_adpcm_music_pair_terminal, spiram_adpcm_music_refill_pairs
    SPIRAM_ADPCM_RETURN

spiram_adpcm_phase3:
    SPIRAM_ADPCM_DECODE_BOTH_SHARED          /* 67 */
    SPIRAM_ADPCM_SFX_PHASE3_PRE              /* 28 */
    sbi  SYNC_IO, SYNC_PIN
    SPIRAM_ADPCM_RENDER_OUTPUT
    SPIRAM_ADPCM_MUSIC_PHASE3_POST           /* 41 */
    SPIRAM_ADPCM_RETURN

spiram_adpcm_phase4:
    SPIRAM_ADPCM_SFX_READY                   /* 19 */
    sbrs r16, 0
    rjmp .Lp4_idle
    SPIRAM_ADPCM_SEEK_ACTUAL spiram_adpcm_sfx_refill_pos
    sbi  SYNC_IO, SYNC_PIN
    SPIRAM_ADPCM_RENDER_OUTPUT
    SPIRAM_ADPCM_SEEK_POST_OPEN              /* 5 */
    SPIRAM_ADPCM_UART_RX                     /* 26 */
    SPIRAM_ADPCM_LOOP_RESET_POS              /* 10 */
    SPIRAM_ADPCM_RETURN
.Lp4_idle:
    SPIRAM_ADPCM_SEEK_IDLE
    sbi  SYNC_IO, SYNC_PIN
    SPIRAM_ADPCM_RENDER_OUTPUT
    SPIRAM_ADPCM_SEEK_POST_CLOSED
    SPIRAM_ADPCM_UART_RX
    SPIRAM_ADPCM_LOOP_RESET_POS
    SPIRAM_ADPCM_RETURN

spiram_adpcm_phase5:
    lds  r16, spiram_adpcm_spi_transaction_open
    sbrs r16, 0
    rjmp .Lp5_idle
    SPIRAM_ADPCM_READ_ACTUAL spiram_adpcm_sfx_refill_pos
    sbi  SYNC_IO, SYNC_PIN
    SPIRAM_ADPCM_RENDER_OUTPUT
    SPIRAM_ADPCM_READ_POST_VALID             /* 5 */
    SPIRAM_ADPCM_LOOP_RESET_PAIRS_OR_TX      /* 35 */
    nop
    SPIRAM_ADPCM_RETURN
.Lp5_idle:
    SPIRAM_ADPCM_READ_IDLE
    sbi  SYNC_IO, SYNC_PIN
    SPIRAM_ADPCM_RENDER_OUTPUT
    SPIRAM_ADPCM_READ_POST_INVALID
    SPIRAM_ADPCM_LOOP_RESET_PAIRS_OR_TX
    nop
    SPIRAM_ADPCM_RETURN

spiram_adpcm_phase6:
    SPIRAM_ADPCM_DECODE_BOTH_SHARED
    SPIRAM_ADPCM_UART_RX
    nop
    nop
    sbi  SYNC_IO, SYNC_PIN
    SPIRAM_ADPCM_RENDER_OUTPUT
    SPIRAM_ADPCM_COMMIT_PAIR spiram_adpcm_sfx_fifo, spiram_adpcm_sfx_fifo_valid, spiram_adpcm_sfx_pair_terminal, spiram_adpcm_sfx_refill_pairs
    SPIRAM_ADPCM_RETURN

spiram_adpcm_phase7:
    SPIRAM_ADPCM_DECODE_BOTH_SHARED          /* 67 */
    SPIRAM_ADPCM_MUSIC_PHASE7_PRE            /* 28 */
    sbi  SYNC_IO, SYNC_PIN
    SPIRAM_ADPCM_RENDER_OUTPUT
    SPIRAM_ADPCM_SFX_PHASE7_POST             /* 41 */
    SPIRAM_ADPCM_RETURN

spiram_adpcm_return_common:
    pop  r21
    pop  r20
    pop  r19
    pop  r18
    pop  r17
    pop  r16
    ret

/* Eight absolute JMP entries are enough even though GPIOR2 is a 4-bit
 * scanline epoch. The dispatcher advances the epoch first, then masks its
 * low three bits. Therefore table index 0 corresponds to the wrap from phase
 * 7 to phase 0's successor and the table is rotated by one entry. Absolute
 * JMP is deliberately used because the phase bodies can exceed RJMP range.
 * This is 32 bytes smaller than duplicating the eight-entry table twice. */
spiram_adpcm_phase_table:
    jmp spiram_adpcm_phase7
    jmp spiram_adpcm_phase0
    jmp spiram_adpcm_phase1
    jmp spiram_adpcm_phase2
    jmp spiram_adpcm_phase3
    jmp spiram_adpcm_phase4
    jmp spiram_adpcm_phase5
    jmp spiram_adpcm_phase6


/* ----------------------------------------------------------------------- */
/* VBlank audio continuation.                                              */
/* ----------------------------------------------------------------------- */
/* The old buffered mixer consumes 262 samples/frame: 253 HSync + nine
 * pre/EQ/post-EQ samples. Visible-line code above remains exactly 224 cycles;
 * this slower path only runs with video blanked. Bit 7 marks VBlank so
 * foreground SPI-window users do not treat these calls as safe HSync epochs. */

spiram_adpcm_vblank_spi_xfer:
    out  SPDR_IO, r19
.Lvb_spi_wait:
    in   r0, SPSR_IO
    sbrs r0, SPIF
    rjmp .Lvb_spi_wait
    in   r19, SPDR_IO
    ret

/* r18=0 music, 1 SFX. Fill an empty two-byte FIFO synchronously. */
spiram_adpcm_vblank_fetch:
    tst  r18
    brne .Lvb_fetch_sfx_check
    /* Complete a split visible-line loop rewind before fetching music. */
    lds  r16, spiram_adpcm_music_loop_reset_pending
    tst  r16
    breq .Lvb_fetch_music_check
    lds  r16, spiram_adpcm_music_stream_start
    sts  spiram_adpcm_music_refill_pos, r16
    lds  r16, spiram_adpcm_music_stream_start+1
    sts  spiram_adpcm_music_refill_pos+1, r16
    lds  r16, spiram_adpcm_music_stream_start+2
    sts  spiram_adpcm_music_refill_pos+2, r16
    lds  r16, spiram_adpcm_music_total_pairs
    sts  spiram_adpcm_music_refill_pairs, r16
    lds  r16, spiram_adpcm_music_total_pairs+1
    sts  spiram_adpcm_music_refill_pairs+1, r16
    sts  spiram_adpcm_music_loop_reset_pending, r1
.Lvb_fetch_music_check:
    lds  r16, spiram_adpcm_music_fifo_valid
    tst  r16
    breq .Lvb_mf_empty
    rjmp .Lvb_fetch_done
.Lvb_mf_empty:
    lds  r16, spiram_adpcm_music_refill_pairs
    lds  r17, spiram_adpcm_music_refill_pairs+1
    mov  r19, r16
    or   r19, r17
    brne .Lvb_mf_pairs
    rjmp .Lvb_fetch_done
.Lvb_mf_pairs:
    lds  r20, spiram_adpcm_music_refill_pos
    lds  r21, spiram_adpcm_music_refill_pos+1
    lds  ZL, spiram_adpcm_music_refill_pos+2
    rjmp .Lvb_fetch_common
.Lvb_fetch_sfx_check:
    lds  r16, spiram_adpcm_sfx_fifo_valid
    tst  r16
    breq .Lvb_sf_empty
    rjmp .Lvb_fetch_done
.Lvb_sf_empty:
    lds  r16, spiram_adpcm_sfx_refill_pairs
    lds  r17, spiram_adpcm_sfx_refill_pairs+1
    mov  r19, r16
    or   r19, r17
    brne .Lvb_sf_pairs
    rjmp .Lvb_fetch_done
.Lvb_sf_pairs:
    lds  r20, spiram_adpcm_sfx_refill_pos
    lds  r21, spiram_adpcm_sfx_refill_pos+1
    lds  ZL, spiram_adpcm_sfx_refill_pos+2
.Lvb_fetch_common:
    lds  r19, spiram_adpcm_spi_enabled
    tst  r19
    brne .Lvb_spi_enabled
    rjmp .Lvb_fetch_done
.Lvb_spi_enabled:
    cbi  SPIRAM_CS_IO, SPIRAM_CS_BIT
    ldi  r19, 0x03
    rcall spiram_adpcm_vblank_spi_xfer
    mov  r19, ZL
    rcall spiram_adpcm_vblank_spi_xfer
    mov  r19, r21
    rcall spiram_adpcm_vblank_spi_xfer
    mov  r19, r20
    rcall spiram_adpcm_vblank_spi_xfer
    clr  r19
    rcall spiram_adpcm_vblank_spi_xfer
    mov  r20, r19
    clr  r19
    rcall spiram_adpcm_vblank_spi_xfer
    mov  r21, r19
    sbi  SPIRAM_CS_IO, SPIRAM_CS_BIT
    clr  r19
    cpi  r16, 1
    cpc  r17, r1
    brne .Lvb_fetch_not_terminal
    ldi  r19, 1
.Lvb_fetch_not_terminal:
    subi r16, 1
    sbci r17, 0
    tst  r18
    brne .Lvb_fetch_store_sfx
    sts  spiram_adpcm_music_fifo, r20
    sts  spiram_adpcm_music_fifo+1, r21
    ldi  r20, 3
    sts  spiram_adpcm_music_fifo_valid, r20
    sts  spiram_adpcm_music_pair_terminal, r19
    sts  spiram_adpcm_music_refill_pairs, r16
    sts  spiram_adpcm_music_refill_pairs+1, r17
    lds  ZL, spiram_adpcm_music_refill_pos
    lds  ZH, spiram_adpcm_music_refill_pos+1
    lds  r19, spiram_adpcm_music_refill_pos+2
    rjmp .Lvb_fetch_advance
.Lvb_fetch_store_sfx:
    sts  spiram_adpcm_sfx_fifo, r20
    sts  spiram_adpcm_sfx_fifo+1, r21
    ldi  r20, 3
    sts  spiram_adpcm_sfx_fifo_valid, r20
    sts  spiram_adpcm_sfx_pair_terminal, r19
    sts  spiram_adpcm_sfx_refill_pairs, r16
    sts  spiram_adpcm_sfx_refill_pairs+1, r17
    lds  ZL, spiram_adpcm_sfx_refill_pos
    lds  ZH, spiram_adpcm_sfx_refill_pos+1
    lds  r19, spiram_adpcm_sfx_refill_pos+2
.Lvb_fetch_advance:
    adiw ZL, 2
    adc  r19, r1
    tst  r18
    brne .Lvb_fetch_advance_sfx
    sts  spiram_adpcm_music_refill_pos, ZL
    sts  spiram_adpcm_music_refill_pos+1, ZH
    sts  spiram_adpcm_music_refill_pos+2, r19
    ret
.Lvb_fetch_advance_sfx:
    sts  spiram_adpcm_sfx_refill_pos, ZL
    sts  spiram_adpcm_sfx_refill_pos+1, ZH
    sts  spiram_adpcm_sfx_refill_pos+2, r19
.Lvb_fetch_done:
    ret

/* r18=0 music, 1 SFX. Visible phase-1/5 read already advanced its cursor;
 * rewind it and discard the transient latch so the synchronous fetch rereads
 * that exact pair. */
spiram_adpcm_vblank_rollback:
    tst  r18
    brne .Lvb_rb_sfx
    lds  ZL, spiram_adpcm_music_refill_pos
    lds  ZH, spiram_adpcm_music_refill_pos+1
    lds  r16, spiram_adpcm_music_refill_pos+2
    rjmp .Lvb_rb_common
.Lvb_rb_sfx:
    lds  ZL, spiram_adpcm_sfx_refill_pos
    lds  ZH, spiram_adpcm_sfx_refill_pos+1
    lds  r16, spiram_adpcm_sfx_refill_pos+2
.Lvb_rb_common:
    sbiw ZL, 2
    sbc  r16, r1
    tst  r18
    brne .Lvb_rb_store_sfx
    sts  spiram_adpcm_music_refill_pos, ZL
    sts  spiram_adpcm_music_refill_pos+1, ZH
    sts  spiram_adpcm_music_refill_pos+2, r16
    rjmp .Lvb_rb_done
.Lvb_rb_store_sfx:
    sts  spiram_adpcm_sfx_refill_pos, ZL
    sts  spiram_adpcm_sfx_refill_pos+1, ZH
    sts  spiram_adpcm_sfx_refill_pos+2, r16
.Lvb_rb_done:
    sts  spiram_adpcm_spi_fetch_valid, r1
    ret

/* r18=0 music,1 SFX: consume FIFO slot 0 and clear current_end. */
spiram_adpcm_vblank_slot0:
    rcall spiram_adpcm_vblank_fetch
    tst  r18
    brne .Lvb_slot0_sfx
    lds  r16, spiram_adpcm_music_fifo_valid
    sbrs r16, 0
    ret
    lds  r17, spiram_adpcm_music_fifo
    out  MUSIC_PACKED_IO, r17
    andi r16, 0xfe
    sts  spiram_adpcm_music_fifo_valid, r16
    sts  spiram_adpcm_music_current_end, r1
    ret
.Lvb_slot0_sfx:
    lds  r16, spiram_adpcm_sfx_fifo_valid
    sbrs r16, 0
    ret
    lds  r17, spiram_adpcm_sfx_fifo
    out  SFX_PACKED_IO, r17
    andi r16, 0xfe
    sts  spiram_adpcm_sfx_fifo_valid, r16
    sts  spiram_adpcm_sfx_current_end, r1
    ret

spiram_adpcm_vblank_phase3:
    lds  r16, spiram_adpcm_sfx_active
    tst  r16
    breq .Lvb_p3_music
    rcall spiram_adpcm_sfx_phase3_shared
.Lvb_p3_music:
    lds  r16, spiram_adpcm_music_active
    tst  r16
    breq .Lvb_p3_done
    lds  r16, spiram_adpcm_music_current_end
    tst  r16
    breq .Lvb_p3_next
    lds  r16, spiram_adpcm_music_loop
    tst  r16
    breq .Lvb_p3_stop
    sts  spiram_adpcm_music_adpcm_state, r1
    sts  spiram_adpcm_music_current_end, r1
    ldi  r16, 128
    sts  spiram_adpcm_music_accumulator, r16
    ldi  r18, 0
    rcall spiram_adpcm_vblank_slot0
    ret
.Lvb_p3_stop:
    sts  spiram_adpcm_music_active, r1
    sts  spiram_adpcm_music_volume, r1
    sts  spiram_adpcm_music_refill_pairs, r1
    sts  spiram_adpcm_music_refill_pairs+1, r1
    out  MUSIC_PACKED_IO, r1
    ret
.Lvb_p3_next:
    ldi  r18, 0
    rcall spiram_adpcm_vblank_slot0
    lds  r17, spiram_adpcm_music_pair_terminal
    lds  r16, spiram_adpcm_music_loop
    and  r17, r16
    sts  spiram_adpcm_music_loop_reset_pending, r17
.Lvb_p3_done:
    ret

spiram_adpcm_vblank_phase7:
    lds  r16, spiram_adpcm_music_active
    tst  r16
    breq .Lvb_p7_sfx
    rcall spiram_adpcm_music_phase7_shared
.Lvb_p7_sfx:
    lds  r16, spiram_adpcm_sfx_active
    tst  r16
    breq .Lvb_p7_pending
    lds  r16, spiram_adpcm_sfx_current_end
    tst  r16
    breq .Lvb_p7_next
    sts  spiram_adpcm_sfx_active, r1
    sts  spiram_adpcm_sfx_volume, r1
    sts  spiram_adpcm_sfx_refill_pairs, r1
    sts  spiram_adpcm_sfx_refill_pairs+1, r1
    out  SFX_PACKED_IO, r1
    ret
.Lvb_p7_next:
    ldi  r18, 1
    rcall spiram_adpcm_vblank_slot0
    ret
.Lvb_p7_pending:
    lds  r16, spiram_adpcm_sfx_pending
    tst  r16
    breq .Lvb_p7_done
    sts  spiram_adpcm_sfx_pending, r1
    sts  spiram_adpcm_sfx_adpcm_state, r1
    sts  spiram_adpcm_sfx_current_end, r1
    ldi  r16, 128
    sts  spiram_adpcm_sfx_accumulator, r16
    ldi  r16, 1
    sts  spiram_adpcm_sfx_active, r16
    lds  r16, spiram_adpcm_sfx_pending_volume
    sts  spiram_adpcm_sfx_volume, r16
    ldi  r18, 1
    rcall spiram_adpcm_vblank_slot0
.Lvb_p7_done:
    ret

spiram_adpcm_vblank_step:
    in   r19, AUDIO_PHASE_IO
    mov  r18, r19
    andi r18, 7                  /* semantic phase executed by this call */
    inc  r19
    andi r19, 15
    ori  r19, 0x80
    out  AUDIO_PHASE_IO, r19

    /* Keep the actual sample time independent of SPI recovery.  The old C
     * ring mixer produced one sample on every kernel sound call; VBlank now
     * does the same before any variable-length abort/refetch work. */
    push r18
    rcall spiram_adpcm_decode_both_shared
    rcall spiram_adpcm_render_output_shared
    pop  r18

    /* A visible seek/read may straddle the first VBlank call.  Resolve it
     * only after this sample has been emitted so SPI state cannot jitter the
     * audio output point within the scanline. */
    lds  r16, spiram_adpcm_spi_transaction_open
    tst  r16
    breq .Lvb_no_open
    sbi  SPIRAM_CS_IO, SPIRAM_CS_BIT
    sts  spiram_adpcm_spi_transaction_open, r1
    sts  spiram_adpcm_spi_fetch_valid, r1
.Lvb_no_open:
    /* A completed visible read is valid only when this call is phase 2/6. */
    lds  r16, spiram_adpcm_spi_fetch_valid
    tst  r16
    breq .Lvb_no_staged
    cpi  r18, 2
    brne .Lvb_stage_sfx
    push r18
    ldi  r18, 0
    rcall spiram_adpcm_vblank_rollback
    rcall spiram_adpcm_vblank_fetch
    pop  r18
    rjmp .Lvb_no_staged
.Lvb_stage_sfx:
    cpi  r18, 6
    brne .Lvb_no_staged
    push r18
    ldi  r18, 1
    rcall spiram_adpcm_vblank_rollback
    rcall spiram_adpcm_vblank_fetch
    pop  r18
.Lvb_no_staged:

    cpi  r18, 3
    brne .Lvb_not_p3
    rcall spiram_adpcm_vblank_phase3
    ret
.Lvb_not_p3:
    cpi  r18, 7
    brne .Lvb_prefetch
    rcall spiram_adpcm_vblank_phase7
    ret
.Lvb_prefetch:
    /* If VBlank itself covers a normal refill-start phase, synchronously keep
     * the corresponding FIFO ready for the upcoming boundary. */
    cpi  r18, 0
    breq .Lvb_pf_music
    cpi  r18, 1
    brne .Lvb_pf_sfx_test
.Lvb_pf_music:
    ldi  r18, 0
    rcall spiram_adpcm_vblank_fetch
    ret
.Lvb_pf_sfx_test:
    cpi  r18, 4
    breq .Lvb_pf_sfx
    cpi  r18, 5
    brne .Lvb_step_done
.Lvb_pf_sfx:
    ldi  r18, 1
    rcall spiram_adpcm_vblank_fetch
.Lvb_step_done:
    ret

/* ----------------------------------------------------------------------- */
/* Kernel entry.                                                           */
/* ----------------------------------------------------------------------- */
update_sound:
    push r16
    push r17
    push r18
    push r19
    push r20
    push r21
    clr  r1

    /* Kernel phase selector: ZL=1 pre/post-EQ, ZL=2 normal HSync,
     * ZL=4 long equalization/serration. */
    sbrc ZL, 0
    rjmp .Leq_path
    sbrs ZL, 1
    rjmp .Ldouble_rate_path

    /* Five cycles total: advance the exposed 4-bit scanline epoch, then
     * reduce the working copy to the low-three-bit scheduler phase. Keeping
     * the mask here costs exactly the cycle formerly used by MOV, so HSync
     * timing is unchanged. */
    in   r16, AUDIO_PHASE_IO
    inc  r16
    andi r16, 15
    out  AUDIO_PHASE_IO, r16
    andi r16, 7

    /* The table contains two-word absolute JMP entries. GNU avr-as can materialize
     * the PM word address directly; clang's AVR assembler cannot, so the
     * syntax-check path converts its byte relocation at run time.  The short
     * branch below replaces the old LSL/JMP cycle difference, keeping this
     * real avr-gcc dispatch at the original 10 cycles. */
#ifndef __clang__
    ldi  ZL, lo8(pm(spiram_adpcm_phase_table))
    ldi  ZH, hi8(pm(spiram_adpcm_phase_table))
#else
    ldi  ZL, lo8(spiram_adpcm_phase_table)
    ldi  ZH, hi8(spiram_adpcm_phase_table)
    lsr  ZH
    ror  ZL
#endif
    /* Each absolute-JMP table entry is two program words. Doubling the index
     * costs one cycle; the table JMP costs one cycle more than RJMP. Together
     * those exactly replace the old two-cycle padding RJMP, so dispatch timing
     * and the HSync edge remain unchanged. */
    lsl  r16
    add  ZL, r16
    adc  ZH, r1
    ijmp


.Leq_path:
    /* Preserve the exact pre/post-EQ rising edge, then advance one audio
     * sample while video is blanked. */
    SPIRAM_ADPCM_PAD 45
    sbi  SYNC_IO, SYNC_PIN
    rcall spiram_adpcm_vblank_step
    rjmp .Lreturn_short

.Ldouble_rate_path:
    /* Long-EQ pulse termination is timer controlled, so there is ample blank
     * time for the same one-sample continuation path. */
    rcall spiram_adpcm_vblank_step
.Lreturn_short:
    clr  r1
    pop  r21
    pop  r20
    pop  r19
    pop  r18
    pop  r17
    pop  r16
    ret

#include "generated/spiram_adpcm_lut.inc"
