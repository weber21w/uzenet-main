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
 *  - post-edge render is 37 cycles and state work has a 41-cycle phase budget
 *  - common register restore/RET is 17 cycles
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
.extern spiram_adpcm_music_total_pairs
.extern spiram_adpcm_music_underruns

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
.extern spiram_adpcm_sfx_underruns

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
 * One decoder remains exactly 30 cycles so every existing HSync/SPI timing
 * point stays unchanged.  The LUT is page-oriented instead of state*8:
 *   code 0 delta page, code 0 next-state page, ... code 3 pages.
 * Each page is 256 bytes.  Do NOT assume the linker places the LUT on a
 * 256-byte absolute boundary: load the complete base address, add the u8
 * state with carry, then add code*512 through ZH.  The following INC ZH
 * selects the matching next-state page.
 */
.macro SPIRAM_ADPCM_DECODE_HEAD PACKIO, STATE
    in   r16, \PACKIO
    mov  r17, r16
    andi r17, 3
    lsr  r16
    lsr  r16
    out  \PACKIO, r16
    lds  r18, \STATE
    ldi  ZL, lo8(spiram_adpcm_lut)
    ldi  ZH, hi8(spiram_adpcm_lut)
    add  ZL, r18
    adc  ZH, r1
    lsl  r17
    add  ZH, r17
.endm

.macro SPIRAM_ADPCM_DECODE_TAIL STATE, ACC, OUT
    lpm  r0, Z
    inc  ZH
    lpm  r18, Z
    sts  \STATE, r18
    lds  \OUT, \ACC
    add  \OUT, r0
    sts  \ACC, \OUT
    /* Full-base page addressing is 28 cycles before this padding.  Keep the
     * decoder at the established 30 cycles so the SPI spacing and HSync edge
     * are unchanged. */
    .rept 2
    nop
    .endr
.endm

.macro SPIRAM_ADPCM_DECODE PACKIO, STATE, ACC, OUT
    SPIRAM_ADPCM_DECODE_HEAD \PACKIO, \STATE
    SPIRAM_ADPCM_DECODE_TAIL \STATE, \ACC, \OUT
.endm

.macro SPIRAM_ADPCM_DECODE_BOTH
    SPIRAM_ADPCM_DECODE MUSIC_PACKED_IO, spiram_adpcm_music_adpcm_state, spiram_adpcm_music_accumulator, r20
    SPIRAM_ADPCM_DECODE SFX_PACKED_IO, spiram_adpcm_sfx_adpcm_state, spiram_adpcm_sfx_accumulator, r21
.endm

/* ----------------------------------------------------------------------- */
/* UART service copied from the stock mixer's fixed-time strategy.         */
/* ----------------------------------------------------------------------- */

/* 21 cycles. Releases PA7 on every received byte so foreground owns readiness. */
.macro SPIRAM_ADPCM_UART_RX
#if UART
    /* 21 cycles whether a byte is waiting or not. Keep r1 zero. */
    lds  r18, uart_rx_head              /* 2 */
    mov  ZL, r18                        /* 3 */
    ldi  ZH, 0                          /* 4 */
    subi ZL, lo8(-(uart_rx_buf))        /* 5 */
    sbci ZH, hi8(-(uart_rx_buf))        /* 6 */
    inc  r18                            /* 7 */
    andi r18, (UART_RX_BUFFER_SIZE - 1) /* 8 */
    lds  r0, _SFR_MEM_ADDR(UCSR0A)      /* 10 */
    sbrc r0, RXC0                       /* 11 (set) / 12 (clear) */
    rjmp 90f                            /* 13 (set) */
    .rept 7                             /* 19 (clear) */
    nop
    .endr
    rjmp 91f                            /* 21 (clear) */
90:
    lds  r0, _SFR_MEM_ADDR(UDR0)        /* 15 (set) */
    st   Z, r0                          /* 17 (set) */
    sts  uart_rx_head, r18              /* 19 (set) */
    cbi  _SFR_IO_ADDR(DDRA), 7          /* 21 (set) */
91:
#else
    .rept 21
    nop
    .endr
#endif
.endm

/* 23 cycles. */
.macro SPIRAM_ADPCM_UART_TX
#if UART
    /* 23 cycles whether blocked, empty, or transmitting. Keep r1 zero. */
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
    .rept 7
    nop
    .endr
    rjmp 94f
93:
    ld   r0, Z
    sts  _SFR_MEM_ADDR(UDR0), r0
    inc  r18
    andi r18, (UART_TX_BUFFER_SIZE - 1)
    sts  uart_tx_tail, r18
94:
#else
    .rept 23
    nop
    .endr
#endif
.endm

/* ----------------------------------------------------------------------- */
/* Common post-edge sample scale/mix/output: 37 cycles.                    */
/* ----------------------------------------------------------------------- */
.macro SPIRAM_ADPCM_RENDER_OUTPUT
    lds  r18, spiram_adpcm_music_volume
    mov  r19, r18
    mul  r20, r18
    mov  r20, r1
    lsr  r19
    ldi  r18, 128
    sub  r18, r19
    add  r20, r18

    lds  r18, spiram_adpcm_sfx_volume
    mov  r19, r18
    mul  r21, r18
    mov  r21, r1
    lsr  r19
    ldi  r18, 128
    sub  r18, r19
    add  r21, r18
    clr  r1

    clr  r19
    add  r20, r21
    adc  r19, r1
    subi r20, 128
    sbci r19, 0

    /* Branchless signed 9-bit saturation. */
    mov  r17, r19
    asr  r17
    mov  r18, r19
    neg  r18
    sbc  r18, r18
    /* r18 is now 0xFF for either overflow direction.  XOR with the
     * arithmetic sign mask leaves 0xFF only for positive overflow.
     * This replaces the old mov/com/and trio with one instruction,
     * paying for OCR2A's required 2-cycle STS without moving HSync. */
    eor  r18, r17
    com  r17
    and  r20, r17
    or   r20, r18
    sts  _SFR_MEM_ADDR(OCR2A), r20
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
    .rept 11
    nop
    .endr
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
    .rept 11
    nop
    .endr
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

/* SFX phase-3 boundary. Exactly 35 cycles on normal/inactive/underflow. */
.macro SPIRAM_ADPCM_SFX_PHASE3_PRE
    lds  r16, spiram_adpcm_sfx_active
    tst  r16
    breq 30f
    lds  r16, spiram_adpcm_sfx_fifo_valid
    sbrs r16, 1
    rjmp 31f
    lds  r17, spiram_adpcm_sfx_fifo+1
    out  SFX_PACKED_IO, r17
    andi r16, 0xfd
    sts  spiram_adpcm_sfx_fifo_valid, r16
    lds  r17, spiram_adpcm_sfx_pair_terminal
    sts  spiram_adpcm_sfx_current_end, r17
    .rept 15
    nop
    .endr
    rjmp 32f
30: /* 5 cycles so far; include the final RJMP in the 35-cycle budget. */
    .rept 28
    nop
    .endr
    rjmp 32f
31: /* 9 cycles so far */
    clr  r17
    out  SFX_PACKED_IO, r17
    sts  spiram_adpcm_sfx_current_end, r17
    lds  r16, spiram_adpcm_sfx_underruns
    lds  r17, spiram_adpcm_sfx_underruns+1
    subi r16, 0xff
    sbci r17, 0xff
    sts  spiram_adpcm_sfx_underruns, r16
    sts  spiram_adpcm_sfx_underruns+1, r17
    .rept 12
    nop
    .endr
32:
.endm

/* Music phase-7 boundary. Exactly 35 cycles on normal/inactive/underflow. */
.macro SPIRAM_ADPCM_MUSIC_PHASE7_PRE
    lds  r16, spiram_adpcm_music_active
    tst  r16
    breq 40f
    lds  r16, spiram_adpcm_music_fifo_valid
    sbrs r16, 1
    rjmp 41f
    lds  r17, spiram_adpcm_music_fifo+1
    out  MUSIC_PACKED_IO, r17
    andi r16, 0xfd
    sts  spiram_adpcm_music_fifo_valid, r16
    lds  r17, spiram_adpcm_music_pair_terminal
    sts  spiram_adpcm_music_current_end, r17
    .rept 15
    nop
    .endr
    rjmp 42f
40:
    .rept 28
    nop
    .endr
    rjmp 42f
41:
    clr  r17
    out  MUSIC_PACKED_IO, r17
    sts  spiram_adpcm_music_current_end, r17
    lds  r16, spiram_adpcm_music_underruns
    lds  r17, spiram_adpcm_music_underruns+1
    subi r16, 0xff
    sbci r17, 0xff
    sts  spiram_adpcm_music_underruns, r16
    sts  spiram_adpcm_music_underruns+1, r17
    .rept 12
    nop
    .endr
42:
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
    .rept 7
    nop
    .endr
    rjmp 59f
58: /* Defensive loop-boundary underflow; rare/error path may be shorter. */
    clr  r17
    out  MUSIC_PACKED_IO, r17
    lds  r16, spiram_adpcm_music_underruns
    lds  r17, spiram_adpcm_music_underruns+1
    subi r16, 0xff
    sbci r17, 0xff
    sts  spiram_adpcm_music_underruns, r16
    sts  spiram_adpcm_music_underruns+1, r17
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
    .rept 33
    nop
    .endr
    rjmp 59f
52: /* non-loop terminal stop: 14 -> 41 including final jump */
    clr  r16
    sts  spiram_adpcm_music_active, r16
    sts  spiram_adpcm_music_volume, r16
    sts  spiram_adpcm_music_current_end, r16
    sts  spiram_adpcm_music_refill_pairs, r16
    sts  spiram_adpcm_music_refill_pairs+1, r16
    out  MUSIC_PACKED_IO, r16
    .rept 12
    nop
    .endr
    rjmp 59f
54: /* normal underflow enters at cycle 14; defensive but held to 41. */
    clr  r17
    out  MUSIC_PACKED_IO, r17
    sts  spiram_adpcm_music_current_end, r17
    lds  r16, spiram_adpcm_music_underruns
    lds  r17, spiram_adpcm_music_underruns+1
    subi r16, 0xff
    sbci r17, 0xff
    sts  spiram_adpcm_music_underruns, r16
    sts  spiram_adpcm_music_underruns+1, r17
    .rept 12
    nop
    .endr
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
    .rept 18
    nop
    .endr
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
    .rept 16
    nop
    .endr
    rjmp 69f
62: /* Active underflow. */
    clr  r17
    out  SFX_PACKED_IO, r17
    sts  spiram_adpcm_sfx_current_end, r17
    lds  r16, spiram_adpcm_sfx_underruns
    lds  r17, spiram_adpcm_sfx_underruns+1
    subi r16, 0xff
    sbci r17, 0xff
    sts  spiram_adpcm_sfx_underruns, r16
    sts  spiram_adpcm_sfx_underruns+1, r17
    .rept 10
    nop
    .endr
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
    .rept 30
    nop
    .endr
69:
.endm

/* Phase-4 half of music loop cursor reset: exactly 14 cycles. */
.macro SPIRAM_ADPCM_LOOP_RESET_POS
    lds  r16, spiram_adpcm_music_loop_reset_pending
    tst  r16
    breq 70f
    clr  r17
    sts  spiram_adpcm_music_refill_pos, r17
    sts  spiram_adpcm_music_refill_pos+1, r17
    sts  spiram_adpcm_music_refill_pos+2, r17
    nop
    rjmp 71f
70:
    .rept 9
    nop
    .endr
71:
.endm

/* Phase-5 half: either restore pair count (skip one TX) or TX. 35 cycles. */
.macro SPIRAM_ADPCM_LOOP_RESET_PAIRS_OR_TX
    lds  r16, spiram_adpcm_music_loop_reset_pending
    tst  r16
    breq 80f
    lds  r16, spiram_adpcm_music_total_pairs
    lds  r17, spiram_adpcm_music_total_pairs+1
    sts  spiram_adpcm_music_refill_pairs, r16
    sts  spiram_adpcm_music_refill_pairs+1, r17
    clr  r16
    sts  spiram_adpcm_music_loop_reset_pending, r16
    .rept 18
    nop
    .endr
    rjmp 81f
80:
    SPIRAM_ADPCM_UART_TX
    .rept 7
    nop
    .endr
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
    .rept 36
    nop
    .endr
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
    SPIRAM_ADPCM_DECODE_BOTH
    .rept 13
    nop
    .endr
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
    SPIRAM_ADPCM_DECODE_BOTH
    .rept 30
    nop
    .endr
.endm

/* Fixed 6-cycle transaction/fetch-valid bookkeeping. */
.macro SPIRAM_ADPCM_SEEK_POST_OPEN
    ldi  r16, 1
    sts  spiram_adpcm_spi_transaction_open, r16
    clr  r16
    sts  spiram_adpcm_spi_fetch_valid, r16
.endm
.macro SPIRAM_ADPCM_SEEK_POST_CLOSED
    clr  r16
    sts  spiram_adpcm_spi_transaction_open, r16
    sts  spiram_adpcm_spi_fetch_valid, r16
    nop
.endm
.macro SPIRAM_ADPCM_READ_POST_VALID
    clr  r16
    sts  spiram_adpcm_spi_transaction_open, r16
    ldi  r16, 1
    sts  spiram_adpcm_spi_fetch_valid, r16
.endm
.macro SPIRAM_ADPCM_READ_POST_INVALID
    clr  r16
    sts  spiram_adpcm_spi_transaction_open, r16
    sts  spiram_adpcm_spi_fetch_valid, r16
    nop
.endm

.macro SPIRAM_ADPCM_RETURN
    clr  r1
    pop  r21
    pop  r20
    pop  r19
    pop  r18
    pop  r17
    pop  r16
    ret
.endm

/* ----------------------------------------------------------------------- */
/* Phase implementations. Each reaches SBI at phase cycle 95.              */
/* ----------------------------------------------------------------------- */

spiram_adpcm_phase0:
    SPIRAM_ADPCM_MUSIC_READY                 /* 19 */
    sbrs r16, 0                       /* actual +2, idle +1 */
    rjmp .Lp0_idle                    /* idle +2: actual 21, idle 22 */
    SPIRAM_ADPCM_SEEK_ACTUAL spiram_adpcm_music_refill_pos /* +74 => 95 */
    brts .+2                    /* serration: COMPB raises SYNC */
    sbi  SYNC_IO, SYNC_PIN
    SPIRAM_ADPCM_RENDER_OUTPUT
    SPIRAM_ADPCM_SEEK_POST_OPEN              /* 6 */
    SPIRAM_ADPCM_UART_RX                     /* 21 */
    .rept 14                          /* worker = 41 */
    nop
    .endr
    SPIRAM_ADPCM_RETURN
.Lp0_idle:
    SPIRAM_ADPCM_SEEK_IDLE                   /* 73 => 95 */
    brts .+2                    /* serration: COMPB raises SYNC */
    sbi  SYNC_IO, SYNC_PIN
    SPIRAM_ADPCM_RENDER_OUTPUT
    SPIRAM_ADPCM_SEEK_POST_CLOSED            /* 6 */
    SPIRAM_ADPCM_UART_RX                     /* 21 */
    .rept 14
    nop
    .endr
    SPIRAM_ADPCM_RETURN

spiram_adpcm_phase1:
    lds  r16, spiram_adpcm_spi_transaction_open
    sbrs r16, 0                       /* actual 4, idle 3 */
    rjmp .Lp1_idle                    /* idle 5 */
    SPIRAM_ADPCM_READ_ACTUAL spiram_adpcm_music_refill_pos /* +91 => 95 */
    brts .+2                    /* serration: COMPB raises SYNC */
    sbi  SYNC_IO, SYNC_PIN
    SPIRAM_ADPCM_RENDER_OUTPUT
    SPIRAM_ADPCM_READ_POST_VALID             /* 6 */
    SPIRAM_ADPCM_UART_TX                     /* 23 */
    .rept 12                          /* worker = 41 */
    nop
    .endr
    SPIRAM_ADPCM_RETURN
.Lp1_idle:
    SPIRAM_ADPCM_READ_IDLE                   /* +90 => 95 */
    brts .+2                    /* serration: COMPB raises SYNC */
    sbi  SYNC_IO, SYNC_PIN
    SPIRAM_ADPCM_RENDER_OUTPUT
    SPIRAM_ADPCM_READ_POST_INVALID
    SPIRAM_ADPCM_UART_TX
    .rept 12
    nop
    .endr
    SPIRAM_ADPCM_RETURN

spiram_adpcm_phase2:
    SPIRAM_ADPCM_DECODE_BOTH                 /* 60 */
    SPIRAM_ADPCM_UART_RX                     /* 21 */
    .rept 14
    nop
    .endr
    brts .+2                    /* serration: COMPB raises SYNC */
    sbi  SYNC_IO, SYNC_PIN
    SPIRAM_ADPCM_RENDER_OUTPUT
    SPIRAM_ADPCM_COMMIT_PAIR spiram_adpcm_music_fifo, spiram_adpcm_music_fifo_valid, spiram_adpcm_music_pair_terminal, spiram_adpcm_music_refill_pairs
    SPIRAM_ADPCM_RETURN

spiram_adpcm_phase3:
    SPIRAM_ADPCM_DECODE_BOTH                 /* 60 */
    SPIRAM_ADPCM_SFX_PHASE3_PRE              /* 35 */
    brts .+2                    /* serration: COMPB raises SYNC */
    sbi  SYNC_IO, SYNC_PIN
    SPIRAM_ADPCM_RENDER_OUTPUT
    SPIRAM_ADPCM_MUSIC_PHASE3_POST           /* 41 */
    SPIRAM_ADPCM_RETURN

spiram_adpcm_phase4:
    SPIRAM_ADPCM_SFX_READY                   /* 19 */
    sbrs r16, 0
    rjmp .Lp4_idle
    SPIRAM_ADPCM_SEEK_ACTUAL spiram_adpcm_sfx_refill_pos
    brts .+2                    /* serration: COMPB raises SYNC */
    sbi  SYNC_IO, SYNC_PIN
    SPIRAM_ADPCM_RENDER_OUTPUT
    SPIRAM_ADPCM_SEEK_POST_OPEN              /* 6 */
    SPIRAM_ADPCM_UART_RX                     /* 21 */
    SPIRAM_ADPCM_LOOP_RESET_POS              /* 14 */
    SPIRAM_ADPCM_RETURN
.Lp4_idle:
    SPIRAM_ADPCM_SEEK_IDLE
    brts .+2                    /* serration: COMPB raises SYNC */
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
    brts .+2                    /* serration: COMPB raises SYNC */
    sbi  SYNC_IO, SYNC_PIN
    SPIRAM_ADPCM_RENDER_OUTPUT
    SPIRAM_ADPCM_READ_POST_VALID             /* 6 */
    SPIRAM_ADPCM_LOOP_RESET_PAIRS_OR_TX      /* 35 */
    SPIRAM_ADPCM_RETURN
.Lp5_idle:
    SPIRAM_ADPCM_READ_IDLE
    brts .+2                    /* serration: COMPB raises SYNC */
    sbi  SYNC_IO, SYNC_PIN
    SPIRAM_ADPCM_RENDER_OUTPUT
    SPIRAM_ADPCM_READ_POST_INVALID
    SPIRAM_ADPCM_LOOP_RESET_PAIRS_OR_TX
    SPIRAM_ADPCM_RETURN

spiram_adpcm_phase6:
    SPIRAM_ADPCM_DECODE_BOTH
    SPIRAM_ADPCM_UART_RX
    .rept 14
    nop
    .endr
    brts .+2                    /* serration: COMPB raises SYNC */
    sbi  SYNC_IO, SYNC_PIN
    SPIRAM_ADPCM_RENDER_OUTPUT
    SPIRAM_ADPCM_COMMIT_PAIR spiram_adpcm_sfx_fifo, spiram_adpcm_sfx_fifo_valid, spiram_adpcm_sfx_pair_terminal, spiram_adpcm_sfx_refill_pairs
    SPIRAM_ADPCM_RETURN

spiram_adpcm_phase7:
    SPIRAM_ADPCM_DECODE_BOTH                 /* 60 */
    SPIRAM_ADPCM_MUSIC_PHASE7_PRE            /* 35 */
    brts .+2                    /* serration: COMPB raises SYNC */
    sbi  SYNC_IO, SYNC_PIN
    SPIRAM_ADPCM_RENDER_OUTPUT
    SPIRAM_ADPCM_SFX_PHASE7_POST             /* 41 */
    SPIRAM_ADPCM_RETURN

/* Sixteen absolute JMP entries keep GPIOR2 as a 4-bit scanline epoch while
 * preserving the low-three-bit scheduler phase. Absolute JMP is deliberately
 * used here: the phase bodies are large enough that RJMP can exceed AVR's
 * +/-2048-word range after final linking. Each entry is two words, so the
 * dispatcher doubles the epoch index before IJMP. */
spiram_adpcm_phase_table:
    jmp spiram_adpcm_phase0
    jmp spiram_adpcm_phase1
    jmp spiram_adpcm_phase2
    jmp spiram_adpcm_phase3
    jmp spiram_adpcm_phase4
    jmp spiram_adpcm_phase5
    jmp spiram_adpcm_phase6
    jmp spiram_adpcm_phase7
    jmp spiram_adpcm_phase0
    jmp spiram_adpcm_phase1
    jmp spiram_adpcm_phase2
    jmp spiram_adpcm_phase3
    jmp spiram_adpcm_phase4
    jmp spiram_adpcm_phase5
    jmp spiram_adpcm_phase6
    jmp spiram_adpcm_phase7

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
    /* T = serration. This BST replaces a two-cycle mode test; the BRTS before
     * each phase's SBI spends the cycle, so HSYNC timing is unchanged. */
    bst ZL,2
.Lvsync_sample:

    /* Five cycles: preserve the old epoch/phase while advancing the 4-bit
     * scanline epoch.  Low three bits remain the scheduler phase. */
    in   r16, AUDIO_PHASE_IO
    mov  r17, r16
    inc  r17
    andi r17, 15
    out  AUDIO_PHASE_IO, r17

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
    /* Generic-core equalization path: keep a deterministic rising edge while
     * servicing UART RX so 57600 bps bursts never overrun during VSync EQ. */
    SPIRAM_ADPCM_UART_RX                     /* 21 */
    .rept 24                                 /* 45 total before rising edge */
    nop
    .endr
    sbi  SYNC_IO, SYNC_PIN
    /* The phase then runs as on any other line, so all 262 lines of a field
     * play one sample. Its own SBI finds SYNC already high. */
    clt
    rjmp .Lvsync_sample

#include "generated/spiram_adpcm_lut.inc"
