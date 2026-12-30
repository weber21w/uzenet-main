/*
 * video_4bpp.S - Naked ASM TIMER1_COMPA_vect + Cycle-Exact 160x112 16-Color 4bpp
 *                Direct SPI-RAM Video Kernel for UzeSWOS Coprocessor Edition.
 *
 * Streams 80 packed 4bpp bytes/line (160 pixels @ exact 9.000 cycles/pixel = 1,440
 * active cycles, dead-center in the 52.6 us NTSC window) directly from 23LC1024 SPI
 * RAM through 256-byte page-aligned SRAM RGB332 palette LUTs (g_pal_hi/g_pal_lo)
 * populated from any of the 7 SWOS pitch weather palettes!
 *
 * Compact looped scanline core + SRAM LUT saves ~3.8 KiB of AVR Flash vs unrolled
 * PROGMEM LUTs while keeping exact 9.000 cycles/pixel and 0-cycle HSYNC jitter.
 */

#include <avr/io.h>

.section .bss
.balign 256
.global g_pal_hi
g_pal_hi:
    .space 256
.balign 256
.global g_pal_lo
g_pal_lo:
    .space 256

.section .text

.extern g_scanline
.extern g_video_spi_enable
.extern g_audio_ring
.extern g_audio_rpos
.extern g_vblank_counter
.extern g_vblank_flag
.extern g_online_active
.extern g_uart_isr_catch_en
.extern g_uart_isr_q
.extern g_uart_isr_qh
.extern isr_blank_line_c

/*
 * Exact 0-cycle-jitter lock to TCNT1 == 290 (0x0122).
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
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    ldi  r19, 0xFF           ; (1) SPI dummy MOSI byte (TCNT1 == 300 exact!)
.endm

/* ============================================================================
 * Naked TIMER1_COMPA_vect: exact 0-jitter NTSC HSYNC + VSYNC + Audio + 4bpp Video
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
    push r18
    push r19
    push r20
    push r21
    push r22
    push r23
    push r26
    push r27

    /* 1. Start HSYNC/VSYNC falling edge immediately */
    cbi  _SFR_IO_ADDR(PORTB), 0

    lds  r24, g_scanline
    lds  r25, g_scanline+1
    tst  r25
    brne .L_do_hsync
    cpi  r24, 9
    brsh .L_do_hsync

    /* VSYNC lines 0..8 */
    call isr_blank_line_c
    rjmp .L_isr_exit

.L_do_hsync:
    /* Standard HSYNC pulse (~4.75 us = 136 cycles).
     * With g_uart_isr_catch_en, catch 1 UART RX byte on every scanline (15.7 kB/s)
     * so 9600/115200/149148 bps never overrun even across active lines 62..173!
     * LOCK_TCNT1_290 guarantees exact 0-cycle pixel jitter on active lines. */
    lds  r18, g_uart_isr_catch_en
    tst  r18
    brne .L_hsync_uart

.L_hsync_plain:
    ldi  r18, 33
3:
    dec  r18
    brne 3b
    sbi  _SFR_IO_ADDR(PORTB), 0
    rjmp .L_after_hsync

.L_hsync_uart:
    /* Catch #1 early (t ~55 cyc) so 3.58 Mbps (79 cyc/B) never exceeds 1 byte in FIFO! */
    lds  r18, UCSR0A
    sbrs r18, RXC0
    rjmp .L_uart_c1_none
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
    ldi  r18, 13
    rjmp 4f
.L_uart_c1_none:
    ldi  r18, 19
4:
    dec  r18
    brne 4b
    /* Catch #2 mid/late HSYNC (t ~115 cyc, gap <= 63 cyc!) */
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
    ldi  r18, 8
    rjmp 5f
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
    brsh .L_blank_path
    rjmp .L_active_path

.L_blank_path:
    /* Drain UART RX FIFO before/after blank work (HSYNC already ended -> 0 jitter!) */
    rcall .L_uart_drain_all
.L_blank_call:
    /* Ultra-fast 40-cycle inline blanking path for 3.58 Mbps zero-overrun UART!
     * Only fall back to C on PREFETCH_LINE (61) or online PA7 safety line (44). */
    tst  r25
    brne .L_blank_fast
    cpi  r24, 61
    breq .L_blank_slow
    cpi  r24, 44
    brne .L_blank_fast
    lds  r18, g_online_active
    tst  r18
    brne .L_blank_slow
.L_blank_fast:
    /* Feed 15,734.26 Hz Audio PWM (18 cycles) */
    lds  r30, g_audio_rpos
    lds  r31, g_audio_rpos+1
    movw r26, r30
    subi r26, lo8(-(g_audio_ring))
    sbci r27, hi8(-(g_audio_ring))
    ld   r18, X
    sts  OCR2A, r18
    adiw r30, 1
    andi r31, 0x01
    sts  g_audio_rpos, r30
    sts  g_audio_rpos+1, r31
    /* Check VBLANK_LINE == 174 */
    tst  r25
    brne .L_blank_inc
    cpi  r24, 174
    brne .L_blank_inc
    ldi  r18, 1
    sts  g_vblank_flag, r18
    lds  r30, g_vblank_counter
    lds  r31, g_vblank_counter+1
    adiw r30, 1
    sts  g_vblank_counter, r30
    sts  g_vblank_counter+1, r31
.L_blank_inc:
    /* g_scanline = (g_scanline + 1) % 262 */
    adiw r24, 1
    cpi  r25, 1
    brne .L_blank_store_sl
    cpi  r24, 6                    ; 262 == 0x0106
    brlo .L_blank_store_sl
    clr  r24
    clr  r25
.L_blank_store_sl:
    sts  g_scanline, r24
    sts  g_scanline+1, r25
    rjmp .L_blank_post_chk
.L_blank_slow:
    call isr_blank_line_c
.L_blank_post_chk:
    rcall .L_uart_drain_all
    rjmp .L_isr_exit

.L_uart_drain_all:
    lds  r18, g_uart_isr_catch_en
    tst  r18
    breq .L_uart_drain_ret
.L_uart_drain_loop:
    lds  r18, UCSR0A
    sbrs r18, RXC0
    ret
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
    rjmp .L_uart_drain_loop
.L_uart_drain_ret:
    ret

.L_active_path:
    /* ---- ACTIVE SCANLINE FAST PATH (lines 62..173, 112 lines x 80 B/line) ---- */
    ldi  r19, 0xFF
    out  _SFR_IO_ADDR(SPDR), r19   ; Kick SPI byte 0 immediately!

    /* Feed 15,734.26 Hz Audio PWM inside NTSC back porch */
    lds  r30, g_audio_rpos
    lds  r31, g_audio_rpos+1
    movw r26, r30
    subi r26, lo8(-(g_audio_ring))
    sbci r27, hi8(-(g_audio_ring))
    ld   r18, X
    sts  OCR2A, r18
    adiw r30, 1
    andi r31, 0x01                 ; AUDIO_RING_MASK = 511
    sts  g_audio_rpos, r30
    sts  g_audio_rpos+1, r31

    push r16
    push r17

    /* Load 256-byte-aligned SRAM palette page addresses */
    ldi  r22, hi8(g_pal_hi)
    ldi  r23, hi8(g_pal_lo)
    ldi  r20, 39                   ; 39 pairs = 78 bytes (0..77)

    /* Exact 0-cycle-jitter lock to TCNT1 == 300 */
    LOCK_TCNT1_290

    in   r16, _SFR_IO_ADDR(SPDR)   ; TCNT1 == 301
    out  _SFR_IO_ADDR(SPDR), r19   ; TCNT1 == 302 (kick byte 1)
    rjmp .+0
    rjmp .+0
    rjmp .+0
    nop                            ; TCNT1 == 310

    /* Looped 78 streaming bytes (exact 18 cycles/byte = 9.000 clks/pixel!) */
.L_pix_loop:
    /* Byte A: r16 -> r17 */
    mov  r30, r16                  ; clk 0      (1)
    mov  r31, r22                  ; clk 1      (1)
    ld   r18, Z                    ; clk 2..3   (2)
    nop                            ; clk 4      (1)
    out  _SFR_IO_ADDR(PORTC), r18  ; clk 5      (1) -> LEFT pixel OUT
    mov  r31, r23                  ; clk 6      (1)
    ld   r18, Z                    ; clk 7..8   (2)
    nop                            ; clk 9      (1)
    in   r17, _SFR_IO_ADDR(SPDR)   ; clk 10     (1)
    out  _SFR_IO_ADDR(SPDR), r19   ; clk 11     (1)
    rjmp .+0                       ; clk 12..13 (2)
    out  _SFR_IO_ADDR(PORTC), r18  ; clk 14     (1) -> RIGHT pixel OUT (+9 cyc)
    rjmp .+0                       ; clk 15..16 (2)
    nop                            ; clk 17     (1)

    /* Byte B: r17 -> r16 */
    mov  r30, r17                  ; clk 0      (1)
    mov  r31, r22                  ; clk 1      (1)
    ld   r18, Z                    ; clk 2..3   (2)
    nop                            ; clk 4      (1)
    out  _SFR_IO_ADDR(PORTC), r18  ; clk 5      (1) -> LEFT pixel OUT (+9 cyc)
    mov  r31, r23                  ; clk 6      (1)
    ld   r18, Z                    ; clk 7..8   (2)
    nop                            ; clk 9      (1)
    in   r16, _SFR_IO_ADDR(SPDR)   ; clk 10     (1)
    out  _SFR_IO_ADDR(SPDR), r19   ; clk 11     (1)
    rjmp .+0                       ; clk 12..13 (2)
    out  _SFR_IO_ADDR(PORTC), r18  ; clk 14     (1) -> RIGHT pixel OUT (+9 cyc)
    dec  r20                       ; clk 15     (1)
    brne .L_pix_loop               ; clk 16..17 (2 taken / 1 exit)
    nop                            ; clk 17     (1 on exit -> exact 18 cyc!)

    /* Byte 78 (penultimate: reads byte 79, NO 81st SPI kick) */
    mov  r30, r16
    mov  r31, r22
    ld   r18, Z
    nop
    out  _SFR_IO_ADDR(PORTC), r18  ; Pixel 156
    mov  r31, r23
    ld   r18, Z
    nop
    in   r17, _SFR_IO_ADDR(SPDR)
    nop
    rjmp .+0
    out  _SFR_IO_ADDR(PORTC), r18  ; Pixel 157
    rjmp .+0
    nop

    /* Byte 79 (final: pixels 158..159, holds 9 cyc, blanks to black) */
    mov  r30, r17
    mov  r31, r22
    ld   r18, Z
    nop
    out  _SFR_IO_ADDR(PORTC), r18  ; Pixel 158
    mov  r31, r23
    ld   r18, Z
    nop
    rjmp .+0
    rjmp .+0
    out  _SFR_IO_ADDR(PORTC), r18  ; Pixel 159
    rjmp .+0
    rjmp .+0
    rjmp .+0
    rjmp .+0
    out  _SFR_IO_ADDR(PORTC), r1   ; BLANK to black!

    /* Close SPI RAM sequential read cleanly on last active line (173) */
    lds  r24, g_scanline
    cpi  r24, 173
    brne .L_no_spi_end
    sbi  _SFR_IO_ADDR(PORTA), 4    ; SPIRAM_CS high
    in   r18, _SFR_IO_ADDR(SPSR)
    in   r18, _SFR_IO_ADDR(SPDR)
.L_no_spi_end:
    inc  r24
    sts  g_scanline, r24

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
    pop  r25
    pop  r24
    pop  r1
    pop  r0
    out  _SFR_IO_ADDR(SREG), r0
    pop  r0
    reti
