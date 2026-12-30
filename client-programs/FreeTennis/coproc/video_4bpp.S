/*
 * video_4bpp.S - Naked ASM TIMER1_COMPA_vect + Cycle-Exact 160x168 16-Color 4bpp
 *                Direct SPI-RAM Video Kernel for FreeTennis on ATmega644 @ 28.63636 MHz.
 *
 * Streams 80 packed 4bpp bytes/line (160 pixels @ exact 9.000 cycles/pixel = 1,440
 * active cycles, dead-center in the 52.6 us NTSC window) across 168 active scanlines
 * (lines 38..205) directly from 23LC1024 SPI RAM through PROGMEM 256-byte page-aligned
 * RGB332 palette LUTs (ZERO SRAM used!).
 *
 * Supports instant zero-cost switching between 3 championship court palettes via
 * g_pal_surface: 0 = Hard Court (Cement), 1 = Wimbledon Grass, 2 = Roland-Garros Clay.
 */

#include <avr/io.h>

.section .text

.extern g_scanline
.extern g_video_spi_enable
.extern g_in_stream_mode
.extern g_pal_surface
.extern g_audio_ring
.extern g_audio_rpos
.extern g_uart_isr_catch_en
.extern g_uart_isr_q
.extern g_uart_isr_qh
.extern isr_blank_line_c

/* ============================================================================
 * 256-byte Page-Aligned PROGMEM 4bpp Palette LUTs (1,536 B Flash, 0 B SRAM!)
 * Uzebox RGB332: ((b2 & 3) << 6) | ((g3 & 7) << 3) | (r3 & 7)
 * ============================================================================ */
.macro PAL_CEMENT_ROW
    .byte 0x00, 0x90, 0xE1, 0xF5, 0x19, 0xAA, 0xA1, 0x5B
    .byte 0x09, 0x6F, 0xD1, 0xF1, 0x0E, 0x2F, 0x3E, 0xFF
.endm

.macro PAL_GRASS_ROW
    .byte 0x00, 0x88, 0xE1, 0xFD, 0x18, 0x32, 0x29, 0x52
    .byte 0x08, 0x6F, 0xD1, 0xF1, 0x0E, 0x2F, 0x3E, 0xFF
.endm

.macro PAL_CLAY_ROW
    .byte 0x00, 0x91, 0xE2, 0xB6, 0x0B, 0x1E, 0x15, 0x53
    .byte 0x0A, 0x6F, 0xD1, 0xF1, 0x0E, 0x2F, 0x3E, 0xFF
.endm

.balign 256
pal_hi_cement:
    .irp c, 0x00,0x90,0xE1,0xF5,0x19,0xAA,0xA1,0x5B,0x09,0x6F,0xD1,0xF1,0x0E,0x2F,0x3E,0xFF
    .rept 16
    .byte \c
    .endr
    .endr

.balign 256
pal_lo_cement:
    .rept 16
    PAL_CEMENT_ROW
    .endr

.balign 256
pal_hi_grass:
    .irp c, 0x00,0x88,0xE1,0xFD,0x18,0x32,0x29,0x52,0x08,0x6F,0xD1,0xF1,0x0E,0x2F,0x3E,0xFF
    .rept 16
    .byte \c
    .endr
    .endr

.balign 256
pal_lo_grass:
    .rept 16
    PAL_GRASS_ROW
    .endr

.balign 256
pal_hi_clay:
    .irp c, 0x00,0x91,0xE2,0xB6,0x0B,0x1E,0x15,0x53,0x0A,0x6F,0xD1,0xF1,0x0E,0x2F,0x3E,0xFF
    .rept 16
    .byte \c
    .endr
    .endr

.balign 256
pal_lo_clay:
    .rept 16
    PAL_CLAY_ROW
    .endr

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

/* Two 4bpp pixels in EXACTLY 18 cycles (9 + 9) using PROGMEM 256B LUT pages */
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
    rjmp .+0                           ; clk 21..22 (2)
    out  _SFR_IO_ADDR(PORTC), r1       ; clk 23     (1) -> BLANK to black!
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

    /* VSYNC lines 0..8: delegate to C */
    call isr_blank_line_c
    rjmp .L_isr_exit

.L_do_hsync:
    /* Standard HSYNC pulse (~4.75 us = 136 cycles).
     * On blank lines (<47 or >=192) with g_uart_isr_catch_en, catch 1 UART RX byte! */
    lds  r18, g_uart_isr_catch_en
    tst  r18
    breq .L_hsync_plain
    tst  r25
    brne .L_hsync_uart
    cpi  r24, 174                  ; ACTIVE_END_LINE
    brsh .L_hsync_uart
    cpi  r24, 61                   ; PREFETCH_LINE
    brlo .L_hsync_uart

/* Inline 1-byte UART RX catch macro (5 cyc if empty, 18 cyc if byte caught) */
.macro CATCH_UART_1 lbl_skip
    lds  r18, UCSR0A
    sbrs r18, RXC0
    rjmp \lbl_skip
    lds  r19, UDR0
    lds  r20, g_uart_isr_qh
    mov  r21, r20
    inc  r21
    sts  g_uart_isr_qh, r21
    ldi  r30, lo8(g_uart_isr_q)
    ldi  r31, hi8(g_uart_isr_q)
    add  r30, r20
    adc  r31, r1
    st   Z, r19
.endm

.L_hsync_plain:
    ldi  r18, 37
3:
    dec  r18
    brne 3b
    sbi  _SFR_IO_ADDR(PORTB), 0
    rjmp .L_after_hsync

.L_hsync_uart:
    /* Standard ~128-156 cycle NTSC HSYNC pulse with 3D-safe 3.58 Mbaud UART catches:
     * Catch immediately on entry (drain up to 2 bytes), wait ~48 cyc, catch again,
     * wait ~48 cyc, release HSYNC high! Never drops <= 88 cyc (eq pulse threshold). */
    CATCH_UART_1 .L_u1_done
    CATCH_UART_1 .L_u1_done
.L_u1_done:
    ldi  r18, 16
4:
    dec  r18
    brne 4b
    CATCH_UART_1 .L_u2_done
.L_u2_done:
    ldi  r18, 16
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
    /* Empty UART FIFO right before C call so 3.58 Mbaud never overruns inside isr_blank_line_c! */
    lds  r18, g_uart_isr_catch_en
    tst  r18
    breq .L_blank_call_c
    CATCH_UART_1 .L_blank_call_c
    CATCH_UART_1 .L_blank_call_c
.L_blank_call_c:
    call isr_blank_line_c
    lds  r18, g_uart_isr_catch_en
    tst  r18
    breq .L_blank_done
.L_blank_uart_loop:
    lds  r18, UCSR0A
    sbrs r18, RXC0
    rjmp .L_blank_done
    lds  r19, UDR0
    lds  r20, g_uart_isr_qh
    mov  r21, r20
    inc  r21
    sts  g_uart_isr_qh, r21
    ldi  r30, lo8(g_uart_isr_q)
    ldi  r31, hi8(g_uart_isr_q)
    add  r30, r20
    adc  r31, r1
    st   Z, r19
    rjmp .L_blank_uart_loop
.L_blank_done:
    rjmp .L_isr_exit

.L_active_path:
    /* ---- ACTIVE SCANLINE FAST PATH (lines 38..205, 168 lines x 80 B/line) ---- */
    ldi  r19, 0xFF
    out  _SFR_IO_ADDR(SPDR), r19   ; Kick SPI byte 0 immediately!

    /* Feed 15,734.26 Hz Audio PWM inside NTSC back porch */
    lds  r18, g_in_stream_mode
    tst  r18
    breq .L_audio_mid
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
    rjmp .L_audio_done
.L_audio_mid:
    ldi  r18, 128
    sts  OCR2A, r18
.L_audio_done:

    /* Save callee-saved regs r16, r17 */
    push r16
    push r17

    /* Select PROGMEM 16-color palette pages (0=Cement, 1=Grass, 2=Clay) */
    ldi  r22, hi8(pal_hi_cement)
    ldi  r23, hi8(pal_lo_cement)
    lds  r18, g_pal_surface
    cpi  r18, 1
    brne .L_chk_clay
    ldi  r22, hi8(pal_hi_grass)
    ldi  r23, hi8(pal_lo_grass)
    rjmp .L_pal_ready
.L_chk_clay:
    cpi  r18, 2
    brne .L_pal_ready
    ldi  r22, hi8(pal_hi_clay)
    ldi  r23, hi8(pal_lo_clay)
.L_pal_ready:

    /* Catch 1 UART RX byte inside back-porch slack (~21 cyc <= 58 cyc before TCNT1=290).
     * Guarantees 15,734 B/s ISR capture even across all 144 active lines (> 115.2k baud!)
     * with ZERO video jitter because LOCK_TCNT1_290 re-locks to exact cycle 290! */
    lds  r18, g_uart_isr_catch_en
    tst  r18
    breq .L_act_uart_done
    lds  r18, UCSR0A
    sbrs r18, RXC0
    rjmp .L_act_uart_done
    lds  r19, UDR0
    lds  r20, g_uart_isr_qh
    mov  r21, r20
    inc  r21
    sts  g_uart_isr_qh, r21
    ldi  r30, lo8(g_uart_isr_q)
    ldi  r31, hi8(g_uart_isr_q)
    add  r30, r20
    adc  r31, r1
    st   Z, r19
.L_act_uart_done:

    /* Exact 0-cycle-jitter lock to TCNT1 == 290 */
    LOCK_TCNT1_290

    /* Read byte 0 (completed during back porch), kick byte 1 at TCNT1 == 302. */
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
    pop  r25
    pop  r24
    pop  r1
    pop  r0
    out  _SFR_IO_ADDR(SREG), r0
    pop  r0
    reti
