/*
 * video_ccc.S - Naked ASM TIMER1_COMPA_vect + Cycle-Exact 160x112 Pixel-Exact
 *               2bpp 4-Shade Grayscale Direct SPI-RAM Video Kernel for UzeDuke
 *               on ATmega644 @ 28.63636 MHz.
 *
 * Streams 40 packed 2bpp bytes/line (160 pixels @ exact 9.000 cycles/pixel =
 * 1,440 active cycles, dead-center NTSC) directly from 23LC1024 SPI RAM with
 * ZERO scanline SRAM buffer (saves 384 B SRAM vs CCC!).
 *
 * Uses ATmega644 2-cycle hardware MUL (byte * 4 -> r1 = bits 7:6) for an exact
 * 36.000-cycle 4-pixel inner loop with 35-cycle SPI gap and 0-cost scanline
 * palette switching between:
 *   0: Crisp 4-shade Silver Grayscale (3D viewport)
 *   1: Tactical Steel / Duke Amber / White (Top bar, Bottom HUD, Title, Scoreboard)
 *   2: Security Camera Phosphor Night-Vision Green
 *   3: Pain Flash Crimson (0 UART bytes!)
 *   4: Pickup Flash Gold  (0 UART bytes!)
 */

#include <avr/io.h>

.section .text

.extern g_scanline
.extern g_video_spi_enable
.extern g_in_stream_mode
.extern g_vp_palette
.extern g_menu_mode
.extern g_jitter_base
.extern g_audio_ring
.extern g_audio_rpos
.extern g_uart_isr_catch_en
.extern g_uart_isr_q
.extern g_uart_isr_qh
.extern isr_blank_line_c

/* ============================================================================
 * 32-byte Aligned PROGMEM 2bpp Palette Table (20 B used, 0 B SRAM!)
 * Alignment guarantees (base_lo | idx) NEVER carries into ZH.
 * Uzebox RGB332: ((b2 & 3) << 6) | ((g3 & 7) << 3) | (r3 & 7)
 * ============================================================================ */
.balign 32
pal_2bpp_table:
    /* 0: PAL_GRAY (True neutral grayscale: 0%, 29% RGB(2,2,1), 71% RGB(5,5,2), 100%) */
    .byte 0x00, 0x52, 0xAD, 0xFF
    /* 1: PAL_HUD (Dark Slate, Cool Steel, Duke Gold/Amber, Crisp White) */
    .byte 0x40, 0x92, 0x37, 0xFF
    /* 2: PAL_NIGHTVISION (Black, Dark Green, Bright Phosphor Green, Mint) */
    .byte 0x00, 0x10, 0x28, 0x7F
    /* 3: PAL_PAIN (Deep Blood, Dark Red, Bright Red, Pink-White) */
    .byte 0x01, 0x03, 0x07, 0x6F
    /* 4: PAL_PICKUP (Dark Bronze, Amber, Bright Gold, Pure White) */
    .byte 0x08, 0x1C, 0x37, 0xFF

/*
 * Exact 0-cycle-jitter lock to TCNT1 == 290 (0x0122).
 * Loop is 9 cycles; sled exits at exact TCNT1 == 300.
 */
.macro LOCK_TCNT1_290
1:
    lds  r18, TCNT1L         ; (2)
    lds  r21, TCNT1H         ; (2)
    cpi  r18, 0x22           ; (1) lo8(290) = 34
    ldi  r19, 0x01           ; (1) hi8(290) = 1
    cpc  r21, r19            ; (1)
    brlo 1b                  ; (2 taken / 1 exit)
    subi r18, 0x22           ; (1) delta in 0..8
    cpi  r18, 10             ; (1)
    brlo 2f                  ; (2)
    ldi  r18, 9              ; (1)
2:
    ldi  r30, lo8(pm(3f))    ; (1)
    ldi  r31, hi8(pm(3f))    ; (1)
    add  r30, r18            ; (1)
    adc  r31, r1             ; (1)
    ijmp                     ; (2)
3:
    nop                      ; delta=0 -> 9 nops
    nop                      ; delta=1 -> 8 nops
    nop                      ; delta=2 -> 7 nops
    nop                      ; delta=3 -> 6 nops
    nop                      ; delta=4 -> 5 nops
    nop                      ; delta=5 -> 4 nops
    nop                      ; delta=6 -> 3 nops
    nop                      ; delta=7 -> 2 nops
    nop                      ; delta=8 -> 1 nop
    ldi  r19, 0xFF           ; (1) SPI dummy MOSI byte
.endm

/*
 * Four 2bpp pixels in EXACTLY 36 cycles (9 + 9 + 9 + 9):
 *   Entry: r18 = RGB332 of Pixel 0 of cur_reg (precomputed!),
 *          r21 = 4, r22 = pal_base_lo, r31 = hi8(pal_2bpp_table), r19 = 0xFF.
 *   SPI read at clk 19, SPI kick at clk 20 -> 35-cycle SPI gap (SPI2X needs 16)!
 *   Exit:  r18 = RGB332 of Pixel 0 of next_reg ready for clk 0 of next byte!
 */
.macro PIX2BPP_STREAM cur_reg, next_reg
    out  _SFR_IO_ADDR(PORTC), r18      ; clk  0     (1) === PIXEL 0 OUT ===
    mov  r30, \cur_reg                 ; clk  1     (1)
    swap r30                           ; clk  2     (1) bits 5:4 -> bits 1:0
    andi r30, 3                        ; clk  3     (1)
    or   r30, r22                      ; clk  4     (1)
    lpm  r18, Z                        ; clk  5..7  (3)
    nop                                ; clk  8     (1)
    out  _SFR_IO_ADDR(PORTC), r18      ; clk  9     (1) === PIXEL 1 OUT (+9!) ===
    mov  r30, \cur_reg                 ; clk 10     (1)
    lsr  r30                           ; clk 11     (1)
    lsr  r30                           ; clk 12     (1) bits 3:2 -> bits 1:0
    andi r30, 3                        ; clk 13     (1)
    or   r30, r22                      ; clk 14     (1)
    lpm  r18, Z                        ; clk 15..17 (3)
    out  _SFR_IO_ADDR(PORTC), r18      ; clk 18     (1) === PIXEL 2 OUT (+9!) ===
    in   \next_reg, _SFR_IO_ADDR(SPDR) ; clk 19     (1) read next byte from SPI RAM
    out  _SFR_IO_ADDR(SPDR), r19       ; clk 20     (1) kick byte +2 (35 cyc gap!)
    mov  r30, \cur_reg                 ; clk 21     (1)
    andi r30, 3                        ; clk 22     (1) bits 1:0
    or   r30, r22                      ; clk 23     (1)
    lpm  r18, Z                        ; clk 24..26 (3)
    out  _SFR_IO_ADDR(PORTC), r18      ; clk 27     (1) === PIXEL 3 OUT (+9!) ===
    mul  \next_reg, r21                ; clk 28..29 (2) r1 = (next_reg >> 6) & 3!
    mov  r30, r1                       ; clk 30     (1)
    or   r30, r22                      ; clk 31     (1)
    lpm  r18, Z                        ; clk 32..34 (3)
    nop                                ; clk 35     (1)
.endm

/* Byte 38 (penultimate): reads byte 39, NO 41st SPI kick! */
.macro PIX2BPP_PENULT cur_reg, next_reg
    out  _SFR_IO_ADDR(PORTC), r18      ; clk  0     (1) Pixel 152
    mov  r30, \cur_reg                 ; clk  1     (1)
    swap r30                           ; clk  2     (1)
    andi r30, 3                        ; clk  3     (1)
    or   r30, r22                      ; clk  4     (1)
    lpm  r18, Z                        ; clk  5..7  (3)
    nop                                ; clk  8     (1)
    out  _SFR_IO_ADDR(PORTC), r18      ; clk  9     (1) Pixel 153
    mov  r30, \cur_reg                 ; clk 10     (1)
    lsr  r30                           ; clk 11     (1)
    lsr  r30                           ; clk 12     (1)
    andi r30, 3                        ; clk 13     (1)
    or   r30, r22                      ; clk 14     (1)
    lpm  r18, Z                        ; clk 15..17 (3)
    out  _SFR_IO_ADDR(PORTC), r18      ; clk 18     (1) Pixel 154
    in   \next_reg, _SFR_IO_ADDR(SPDR) ; clk 19     (1) read final byte 39
    nop                                ; clk 20     (1) NO kick!
    mov  r30, \cur_reg                 ; clk 21     (1)
    andi r30, 3                        ; clk 22     (1)
    or   r30, r22                      ; clk 23     (1)
    lpm  r18, Z                        ; clk 24..26 (3)
    out  _SFR_IO_ADDR(PORTC), r18      ; clk 27     (1) Pixel 155
    mul  \next_reg, r21                ; clk 28..29 (2)
    mov  r30, r1                       ; clk 30     (1)
    or   r30, r22                      ; clk 31     (1)
    lpm  r18, Z                        ; clk 32..34 (3)
    nop                                ; clk 35     (1)
.endm

/* Byte 39 (final): outputs pixels 156..159, holds 9 cyc, blanks to black! */
.macro PIX2BPP_LAST cur_reg
    out  _SFR_IO_ADDR(PORTC), r18      ; clk  0     (1) Pixel 156
    mov  r30, \cur_reg                 ; clk  1     (1)
    swap r30                           ; clk  2     (1)
    andi r30, 3                        ; clk  3     (1)
    or   r30, r22                      ; clk  4     (1)
    lpm  r18, Z                        ; clk  5..7  (3)
    nop                                ; clk  8     (1)
    out  _SFR_IO_ADDR(PORTC), r18      ; clk  9     (1) Pixel 157
    mov  r30, \cur_reg                 ; clk 10     (1)
    lsr  r30                           ; clk 11     (1)
    lsr  r30                           ; clk 12     (1)
    andi r30, 3                        ; clk 13     (1)
    or   r30, r22                      ; clk 14     (1)
    lpm  r18, Z                        ; clk 15..17 (3)
    out  _SFR_IO_ADDR(PORTC), r18      ; clk 18     (1) Pixel 158
    clr  r1                            ; clk 19     (1) restore AVR zero reg!
    nop                                ; clk 20     (1)
    mov  r30, \cur_reg                 ; clk 21     (1)
    andi r30, 3                        ; clk 22     (1)
    or   r30, r22                      ; clk 23     (1)
    lpm  r18, Z                        ; clk 24..26 (3)
    out  _SFR_IO_ADDR(PORTC), r18      ; clk 27     (1) Pixel 159
    rjmp .+0                           ; clk 28..29 (2)
    rjmp .+0                           ; clk 30..31 (2)
    rjmp .+0                           ; clk 32..33 (2)
    rjmp .+0                           ; clk 34..35 (2) holds px 159 for 9 cyc
    out  _SFR_IO_ADDR(PORTC), r1       ; clk 36     (1) BLANK to black!
.endm

/* ============================================================================
 * Naked TIMER1_COMPA_vect: exact 0-jitter NTSC HSYNC + VSYNC + Audio + 2bpp Video
 * ============================================================================ */
.global TIMER1_COMPA_vect
TIMER1_COMPA_vect:
    push r0
    in   r0, _SFR_IO_ADDR(SREG)
    push r0
    push r1
    clr  r1
    push r24
    push r25
    push r30
    push r31

    /* 0. Eliminate 0..3 cycle AVR interrupt jitter BEFORE dropping HSYNC! */
    lds  r24, TCNT1L
    lds  r25, g_jitter_base
    cp   r24, r25
    brsh 1f
    sts  g_jitter_base, r24
    mov  r25, r24
1:
    sub  r24, r25
    cpi  r24, 12
    brlo 2f
    ldi  r24, 11
2:
    ldi  r30, lo8(pm(.L_isr_jsled))
    ldi  r31, hi8(pm(.L_isr_jsled))
    add  r30, r24
    adc  r31, r1
    ijmp
.L_isr_jsled:
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop

    /* 1. Start HSYNC/VSYNC falling edge at IDENTICAL cycle on all 262 lines! */
    cbi  _SFR_IO_ADDR(PORTB), 0
    push r18
    push r19
    push r20
    push r21
    push r22
    push r23
    push r26
    push r27

    lds  r24, g_scanline
    lds  r25, g_scanline+1
    tst  r25
    brne .L_do_hsync
    cpi  r24, 9
    brsh .L_do_hsync

    /* VSYNC lines 0..8: delegate to C */
    call isr_blank_line_c
    rjmp .L_isr_exit

.L_do_hsync:
    /* Standard HSYNC pulse (~4.75 us = 136 cycles).
     * On blank lines (<61 or >=174) with g_uart_isr_catch_en, catch 1 UART RX byte! */
    lds  r18, g_uart_isr_catch_en
    tst  r18
    breq .L_hsync_plain
    tst  r25
    brne .L_hsync_uart
    cpi  r24, 174
    brsh .L_hsync_uart
    cpi  r24, 61
    brlo .L_hsync_uart

.L_hsync_plain:
    ldi  r18, 33
3:
    dec  r18
    brne 3b
    sbi  _SFR_IO_ADDR(PORTB), 0
    rjmp .L_after_hsync

.L_hsync_uart:
    ldi  r18, 14
4:
    dec  r18
    brne 4b
    lds  r18, UCSR0A
    sbrs r18, RXC0
    rjmp .L_uart_none
    lds  r19, UDR0
    lds  r20, g_uart_isr_qh
    mov  r21, r20
    inc  r21
    sts  g_uart_isr_qh, r21
    andi r20, 63
    ldi  r30, lo8(g_uart_isr_q)
    ldi  r31, hi8(g_uart_isr_q)
    add  r30, r20
    adc  r31, r1
    st   Z, r19
.L_uart_none:
    ldi  r18, 14
5:
    dec  r18
    brne 5b
    sbi  _SFR_IO_ADDR(PORTB), 0

.L_after_hsync:
    /* 2. Active-line dispatch (lines 62..173 with g_video_spi_enable != 0) */
    lds  r18, g_video_spi_enable
    tst  r18
    breq .L_blank_path
    tst  r25
    brne .L_blank_path
    cpi  r24, 62                   ; ACTIVE_START_LINE
    brlo .L_blank_path
    cpi  r24, 174                  ; ACTIVE_END_LINE
    brlo .L_active_path

.L_blank_path:
    call isr_blank_line_c
    /* Second UART RX catch right before reti on blank lines (max blind <= 135 cyc) */
    lds  r18, g_uart_isr_catch_en
    tst  r18
    breq .L_blank_done
    lds  r18, UCSR0A
    sbrs r18, RXC0
    rjmp .L_blank_done
    lds  r19, UDR0
    lds  r20, g_uart_isr_qh
    mov  r21, r20
    inc  r21
    sts  g_uart_isr_qh, r21
    andi r20, 63
    ldi  r30, lo8(g_uart_isr_q)
    ldi  r31, hi8(g_uart_isr_q)
    add  r30, r20
    adc  r31, r1
    st   Z, r19
.L_blank_done:
    rjmp .L_isr_exit

/* ============================================================================
 * Active Scanline Path (lines 62..173: 112 lines of 160x2bpp from SPI RAM)
 * ============================================================================ */
.L_active_path:
    /* Kick SPI byte 0 IMMEDIATELY during back porch (>60 cyc before read -> 0 WCOL!) */
    ldi  r19, 0xFF
    out  _SFR_IO_ADDR(SPDR), r19

    /* Feed 15,734 Hz audio PWM sample from ring buffer */
    lds  r18, g_in_stream_mode
    tst  r18
    breq .L_no_audio
    lds  r26, g_audio_rpos
    lds  r27, g_audio_rpos+1
    movw r30, r26
    subi r30, lo8(-(g_audio_ring))
    sbci r31, hi8(-(g_audio_ring))
    ld   r18, Z
    sts  OCR2A, r18
    adiw r26, 1
    andi r27, 3                    ; AUDIO_RING_SIZE = 1024 (mask 0x3FF)
    sts  g_audio_rpos, r26
    sts  g_audio_rpos+1, r27
.L_no_audio:

    /* Select scanline palette:
     *   If g_menu_mode != 0 -> PAL_HUD (1) for entire screen
     *   Else if line < 70 (y=0..7) or line >= 154 (y=92..111) -> PAL_HUD (1)
     *   Else (3D viewport y=8..91) -> g_vp_palette (0=Gray, 2=NV, 3=Pain, 4=Pickup) */
    ldi  r20, 1                    ; default PAL_HUD
    lds  r18, g_menu_mode
    tst  r18
    brne .L_pal_ready
    cpi  r24, 70                   ; 62 + 8 (VIEW_Y_START)
    brlo .L_pal_ready
    cpi  r24, 154                  ; 62 + 92 (HUD_Y_START)
    brsh .L_pal_ready
    lds  r20, g_vp_palette
.L_pal_ready:
    lsl  r20
    lsl  r20                       ; pal_id * 4 (0, 4, 8, 12, 16)
    ldi  r22, lo8(pal_2bpp_table)
    add  r22, r20                  ; r22 = aligned base_lo (never carries!)

    /* Exact 0-jitter lock, read completed byte 0, kick byte 1, decode pixel 0 */
    LOCK_TCNT1_290
    ldi  r21, 4                    ; MUL shift-right-6 multiplier
    ldi  r31, hi8(pal_2bpp_table)  ; ZH stays constant for entire scanline!
    in   r26, _SFR_IO_ADDR(SPDR)   ; byte 0 arrived cleanly during back porch!
    out  _SFR_IO_ADDR(SPDR), r19   ; kick byte 1 immediately (26 cyc before read!)
    /* Pre-decode Pixel 0 of byte 0 into r18 */
    mul  r26, r21                  ; (2) r1 = (byte0 >> 6) & 3
    mov  r30, r1                   ; (1)
    or   r30, r22                  ; (1)
    lpm  r18, Z                    ; (3) r18 = RGB332(Pixel 0)

    /* Stream 40 bytes = 160 pixels @ EXACTLY 9.000 cycles/pixel! */
    .rept 19
    PIX2BPP_STREAM r26, r27        ; even bytes 0,2,...,36
    PIX2BPP_STREAM r27, r26        ; odd  bytes 1,3,...,37
    .endr
    PIX2BPP_PENULT r26, r27        ; byte 38 (reads byte 39, no 41st kick)
    PIX2BPP_LAST   r27             ; byte 39 (pixels 156..159, clr r1, blank!)

    /* Close SPI RAM sequential read cleanly on last active line (173) */
    lds  r24, g_scanline
    cpi  r24, 173
    brne .L_no_spi_end
    sbi  _SFR_IO_ADDR(PORTA), 4    ; SPIRAM_CS high
    in   r18, _SFR_IO_ADDR(SPSR)
    in   r18, _SFR_IO_ADDR(SPDR)
.L_no_spi_end:
    inc  r24
    sts  g_scanline, r24           ; 63..174 (hi byte remains 0)

.L_isr_exit:
    pop  r27
    pop  r26
    pop  r23
    pop  r22
    pop  r21
    pop  r20
    pop  r19
    pop  r18
    pop  r31
    pop  r30
    pop  r25
    pop  r24
    pop  r1
    pop  r0
    out  _SFR_IO_ADDR(SREG), r0
    pop  r0
    reti
