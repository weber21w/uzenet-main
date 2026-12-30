/*
 * video.S - 160x112 16-colour video straight from SPI RAM, ATmega644 at 28.63636 MHz.
 * ArduGolf's 4bpp kernel without sound: 80 bytes per line, 9 cycles per pixel, lines 62..173.
 * On blank lines the interrupt also picks up UART bytes while g_rx_en is set, so a 3.58 Mbaud
 * burst survives it.
 */

#include <avr/io.h>

.section .text

.extern g_scanline
.extern g_video_spi_enable
.extern g_rx_en
.extern g_rxp
.extern isr_blank_line_c

/* Palettes: one page for the left pixel, one for the right. Uzebox colour BBGGGRRR. */
#include "palette.inc"
#ifndef SYNC_TCNT
#define SYNC_TCNT 29                   /* earliest reading, 17, + 12 */
#endif
.balign 256
pal_hi:
    .irp c, PALETTE
    .rept 16
    .byte \c
    .endr
    .endr
pal_lo:
    .rept 16
    .byte PALETTE
    .endr

/*
 * Exact 0-cycle-jitter lock to TCNT1 == 290 (0x0122).
 * Loop is 9 cycles so r18 - 0x22 is always in 0..8; 9-nop sled exits at exact
 * TCNT1 == 318 -> Pixel 0 hits PORTC at TCNT1 == 333 (dead-center NTSC!).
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
    ldi  r19, 0xFF           ; (1) SPI dummy MOSI byte (TCNT1 == 300 exact!)
.endm

/*
 * Two 4bpp pixels in EXACTLY 18 cycles (9 + 9) using PROGMEM 256B LUT pages:
 *   r22 = hi8(pal_hi), r23 = hi8(pal_lo)
 *   SPI read at clk 10, next SPI kick at clk 11 -> 17-18 cycle SPI gap!
 */
.macro PIX4BPP_STREAM cur_reg, next_reg
    mov  r30, \cur_reg                 ; clk 0      (1) ZL = cur
    mov  r31, r22                      ; clk 1      (1) ZH = hi8(pal_hi)
    lpm  r18, Z                        ; clk 2..4   (3) left pixel RGB332
    out  _SFR_IO_ADDR(PORTC), r18      ; clk 5      (1) -> LEFT pixel OUT
    mov  r31, r23                      ; clk 6      (1) ZH = hi8(pal_lo)
    lpm  r18, Z                        ; clk 7..9   (3) right pixel RGB332
    in   \next_reg, _SFR_IO_ADDR(SPDR) ; clk 10     (1) read completed next byte
    out  _SFR_IO_ADDR(SPDR), r19       ; clk 11     (1) kick byte +2 (17 cyc gap!)
    rjmp .+0                           ; clk 12..13 (2)
    out  _SFR_IO_ADDR(PORTC), r18      ; clk 14     (1) -> RIGHT pixel OUT (+9 cyc!)
    rjmp .+0                           ; clk 15..16 (2)
    nop                                ; clk 17     (1)
.endm

/* Byte 78 (second-to-last): reads byte 79, NO 81st SPI kick! */
.macro PIX4BPP_PENULT cur_reg, next_reg
    mov  r30, \cur_reg                 ; clk 0      (1)
    mov  r31, r22                      ; clk 1      (1)
    lpm  r18, Z                        ; clk 2..4   (3)
    out  _SFR_IO_ADDR(PORTC), r18      ; clk 5      (1) -> Pixel 156
    mov  r31, r23                      ; clk 6      (1)
    lpm  r18, Z                        ; clk 7..9   (3)
    in   \next_reg, _SFR_IO_ADDR(SPDR) ; clk 10     (1) read final byte 79
    nop                                ; clk 11     (1) NO kick!
    rjmp .+0                           ; clk 12..13 (2)
    out  _SFR_IO_ADDR(PORTC), r18      ; clk 14     (1) -> Pixel 157 (+9 cyc!)
    rjmp .+0                           ; clk 15..16 (2)
    nop                                ; clk 17     (1)
.endm

/* Byte 79 (final): outputs pixels 158..159, holds 9 cyc, blanks to black! */
.macro PIX4BPP_LAST cur_reg
    mov  r30, \cur_reg                 ; clk 0      (1)
    mov  r31, r22                      ; clk 1      (1)
    lpm  r18, Z                        ; clk 2..4   (3)
    out  _SFR_IO_ADDR(PORTC), r18      ; clk 5      (1) -> Pixel 158
    mov  r31, r23                      ; clk 6      (1)
    lpm  r18, Z                        ; clk 7..9   (3)
    rjmp .+0                           ; clk 10..11 (2)
    rjmp .+0                           ; clk 12..13 (2)
    out  _SFR_IO_ADDR(PORTC), r18      ; clk 14     (1) -> Pixel 159 (+9 cyc!)
    rjmp .+0                           ; clk 15..16 (2)
    rjmp .+0                           ; clk 17..18 (2)
    rjmp .+0                           ; clk 19..20 (2)
    rjmp .+0                           ; clk 21..22 (2) -> holds px 159 for 9 cyc
    out  _SFR_IO_ADDR(PORTC), r1       ; clk 23     (1) -> BLANK to black!
.endm

/* ============================================================================
 * Naked TIMER1_COMPA_vect: exact 0-jitter NTSC HSYNC + VSYNC + 4bpp Video
 * ============================================================================ */
.global TIMER1_COMPA_vect
TIMER1_COMPA_vect:
    push r0
    in   r0, _SFR_IO_ADDR(SREG)
    push r0
    push r24
    push r25

    /* 1. Start HSYNC/VSYNC. The interrupt comes a few cycles late, depending on the instruction
     *    or cli() section it met. Wait out the rest, so sync always falls on the same cycle. */
    lds  r24, TCNT1L
    ldi  r25, SYNC_TCNT
    sub  r25, r24
    brcs 2f                            ; more than 12 late: go now
    sbrc r25, 0                        ; +1
    rjmp .+0
    sbrs r25, 1                        ; +2
    rjmp 1f
    rjmp .+0
    nop
1:  sbrs r25, 2                        ; +4
    rjmp 1f
    rjmp .+0
    rjmp .+0
    nop
1:  sbrs r25, 3                        ; +8
    rjmp 2f
    .rept 4
    rjmp .+0
    .endr
    nop
2:  cbi  _SFR_IO_ADDR(PORTB), 0

    push r1
    clr  r1
    push r30
    push r31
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
    /* HSYNC pulse, 136 cycles; on blank lines it also catches a UART byte. */
    lds  r18, g_rx_en
    tst  r18
    breq .L_hsync_plain
    tst  r25
    brne .L_hsync_uart
    cpi  r24, 174
    brsh .L_hsync_uart
    cpi  r24, 61
    brlo .L_hsync_uart

.L_hsync_plain:
    nop
    ldi  r18, 25
3:
    dec  r18
    brne 3b
    sbi  _SFR_IO_ADDR(PORTB), 0
    rjmp .L_after_hsync

.L_hsync_uart:
    nop
    ldi  r18, 6
4:
    dec  r18
    brne 4b
    lds  r18, UCSR0A
    sbrs r18, RXC0
    rjmp .L_uart_none
    lds  r19, UDR0
    lds  r26, g_rxp
    lds  r27, g_rxp+1
    st   X+, r19
    sts  g_rxp, r26
    sts  g_rxp+1, r27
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
    lds  r18, g_rx_en
    tst  r18
    breq .L_blank_done
    lds  r18, UCSR0A
    sbrs r18, RXC0
    rjmp .L_blank_done
    lds  r19, UDR0
    lds  r26, g_rxp
    lds  r27, g_rxp+1
    st   X+, r19
    sts  g_rxp, r26
    sts  g_rxp+1, r27
.L_blank_done:
    rjmp .L_isr_exit

.L_active_path:
    /* ---- ACTIVE SCANLINE FAST PATH (lines 62..173, 112 lines x 80 B/line) ---- */
    ldi  r19, 0xFF
    out  _SFR_IO_ADDR(SPDR), r19   ; Kick SPI byte 0 immediately!

    /* Save callee-saved regs r16, r17 */
    push r16
    push r17

    /* Palette pages */
    ldi  r22, hi8(pal_hi)
    ldi  r23, hi8(pal_lo)

    /* Exact 0-cycle-jitter lock to TCNT1 == 318 */
    LOCK_TCNT1_290

    /* Read byte 0 (completed during back porch), kick byte 1 at TCNT1 == 302.
     * 6-cycle pad aligns start of PIX4BPP_STREAM to TCNT1 == 310 -> first SPDR
     * read hits at TCNT1 == 320 (exact 18-cycle SPI gap >= 16 cycles!). */
    in   r16, _SFR_IO_ADDR(SPDR)   ; TCNT1 == 301
    out  _SFR_IO_ADDR(SPDR), r19   ; TCNT1 == 302 (kick byte 1)
    rjmp .+0                       ; 303..304
    rjmp .+0                       ; 305..306
    rjmp .+0                       ; 307..308
    nop                            ; 309 -> TCNT1 == 310

    /* 78 streaming bytes (39 pairs: bytes 0..77) + byte 78 (no kick) + byte 79 (last) */
    .rept 39
    PIX4BPP_STREAM r16, r17
    PIX4BPP_STREAM r17, r16
    .endr
    PIX4BPP_PENULT r16, r17
    PIX4BPP_LAST   r17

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

    pop  r17
    pop  r16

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
    pop  r1
    pop  r25
    pop  r24
    pop  r0
    out  _SFR_IO_ADDR(SREG), r0
    pop  r0
    reti
