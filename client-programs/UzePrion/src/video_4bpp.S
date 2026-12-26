/*
 * video_4bpp.S - Naked ASM TIMER1_COMPA_vect + Cycle-Exact 160x160 16-Color 4bpp
 *                SPI-RAM Video Kernel for UzePrion on ATmega644 @ 28.636363 MHz.
 *
 * Each scanline streams 80 packed 4bpp bytes directly from 23LC1024 SPI RAM:
 *   - High nibble (bits 7..4) = left pixel  (looked up via YH = hi8(g_pal_hi))
 *   - Low  nibble (bits 3..0) = right pixel (looked up via ZH = hi8(g_pal_lo))
 *   - Exact 18 clocks/byte = 9.000 clocks/pixel -> 1,440 active clocks (160 px!)
 *   - SPI timing: 17 clks out->in, 18 clks out->out (ATmega644 F_CPU/2 hardware safe!)
 *   - Zero jitter (exact TCNT1 lock), 15,734.26 Hz PWM audio, blank-line UART catcher.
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
.global g_line_cache
g_line_cache:
    .space 80

.section .text

.extern g_scanline
.extern g_video_spi_enable
.extern g_video_double_3d
.extern g_in_stream_mode
.extern g_jitter_base
.extern g_audio_ring
.extern g_audio_rpos
.extern g_uart_isr_catch_en
.extern g_uart_isr_q
.extern g_uart_isr_qh
.extern isr_blank_line_c

/* Exact 0-cycle-jitter lock to TCNT1 == 260 (0x0104).
 * Loop is 9 cycles so delta = r18 - 0x04 is in 0..8 -> exits at TCNT1 == 288 exact!
 * Leaves 23 spare cycles/line before OCR1A (1820) so main() stays responsive during active video. */
.macro LOCK_TCNT1_260
1:
    lds  r18, TCNT1L         ; (2)
    lds  r21, TCNT1H         ; (2)
    cpi  r18, 0x04           ; (1) lo8(260)
    ldi  r19, 0x01           ; (1) hi8(260)
    cpc  r21, r19            ; (1)
    brlo 1b                  ; (2 taken / 1 exit)
    subi r18, 0x04           ; (1) delta in 0..8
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
.endm

/* Two crisp 4bpp pixels in EXACTLY 18 clocks (9, 9) using dual 256B LUT pages,
 * simultaneously saving each SPI byte to g_line_cache[80] via X+ (0 extra clks!).
 * Launch SPI (r24=0xFF) at clk 11 -> read completed SPI byte at next clk 10 (17 clks!). */
.macro PIX4BPP_STREAM cur, nxt
    mov  r28, \cur                  ; clk 0      (1) YL = cur
    ld   r18, Y                     ; clk 1..2   (2) left RGB332
    mov  r30, \cur                  ; clk 3      (1) ZL = cur
    out  _SFR_IO_ADDR(PORTC), r18   ; clk 4      (1) -> LEFT PIXEL OUT
    ld   r18, Z                     ; clk 5..6   (2) right RGB332
    st   X+, \cur                   ; clk 7..8   (2) cache byte for 2x odd line!
    nop                             ; clk 9      (1)
    in   \nxt, _SFR_IO_ADDR(SPDR)   ; clk 10     (1) -> 17 clks after prev out
    out  _SFR_IO_ADDR(SPDR), r24    ; clk 11     (1) -> 18 clks after prev out
    nop                             ; clk 12     (1)
    out  _SFR_IO_ADDR(PORTC), r18   ; clk 13     (1) -> RIGHT PIXEL OUT (+9 clks)
    rjmp .+0                        ; clk 14..15 (2)
    rjmp .+0                        ; clk 16..17 (2)
.endm

/* Byte 78 (penultimate): read byte 79, NO byte-80 SPI kick -> exact 80 SPI bytes/line! */
.macro PIX4BPP_PENULT cur, nxt
    mov  r28, \cur                  ; clk 0      (1)
    ld   r18, Y                     ; clk 1..2   (2)
    mov  r30, \cur                  ; clk 3      (1)
    out  _SFR_IO_ADDR(PORTC), r18   ; clk 4      (1) -> LEFT PIXEL OUT
    ld   r18, Z                     ; clk 5..6   (2)
    st   X+, \cur                   ; clk 7..8   (2) cache byte 78
    nop                             ; clk 9      (1)
    in   \nxt, _SFR_IO_ADDR(SPDR)   ; clk 10     (1) -> byte 79
    nop                             ; clk 11     (1) -> NO byte 80 kick!
    nop                             ; clk 12     (1)
    out  _SFR_IO_ADDR(PORTC), r18   ; clk 13     (1) -> RIGHT PIXEL OUT (+9 clks)
    rjmp .+0                        ; clk 14..15 (2)
    rjmp .+0                        ; clk 16..17 (2)
.endm

/* Final byte 79 (pixels 158..159) for SPI line: save byte 79 + blank! */
.macro PIX4BPP_LAST_SAVE cur
    mov  r28, \cur                  ; clk 0      (1)
    ld   r18, Y                     ; clk 1..2   (2)
    mov  r30, \cur                  ; clk 3      (1)
    out  _SFR_IO_ADDR(PORTC), r18   ; clk 4      (1) -> PIXEL 158 OUT
    ld   r18, Z                     ; clk 5..6   (2)
    st   X+, \cur                   ; clk 7..8   (2) cache byte 79
    nop                             ; clk 9      (1)
    nop                             ; clk 10     (1)
    nop                             ; clk 11     (1)
    nop                             ; clk 12     (1)
    out  _SFR_IO_ADDR(PORTC), r18   ; clk 13     (1) -> PIXEL 159 OUT (+9 clks)
    rjmp .+0                        ; clk 14..15 (2)
    rjmp .+0                        ; clk 16..17 (2)
    rjmp .+0                        ; clk 18..19 (2)
    rjmp .+0                        ; clk 20..21 (2) -> hold pixel 159 for 9 clks exact!
    out  _SFR_IO_ADDR(PORTC), r1    ; clk 22     (1) -> blank to black
.endm

/* Odd 3D line replay from g_line_cache[80]: EXACT same 18 clocks (9, 9), ZERO SPI clock! */
.macro PIX4BPP_CACHE cur, nxt
    mov  r28, \cur                  ; clk 0      (1) YL = cur
    ld   r18, Y                     ; clk 1..2   (2) left RGB332
    mov  r30, \cur                  ; clk 3      (1) ZL = cur
    out  _SFR_IO_ADDR(PORTC), r18   ; clk 4      (1) -> LEFT PIXEL OUT
    ld   r18, Z                     ; clk 5..6   (2) right RGB332
    ld   \nxt, X+                   ; clk 7..8   (2) next cached byte
    rjmp .+0                        ; clk 9..10  (2)
    rjmp .+0                        ; clk 11..12 (2)
    out  _SFR_IO_ADDR(PORTC), r18   ; clk 13     (1) -> RIGHT PIXEL OUT (+9 clks)
    rjmp .+0                        ; clk 14..15 (2)
    rjmp .+0                        ; clk 16..17 (2)
.endm

/* Final byte 79 for cached line: NO X+ read past end + blank! */
.macro PIX4BPP_LAST cur
    mov  r28, \cur                  ; clk 0      (1)
    ld   r18, Y                     ; clk 1..2   (2)
    mov  r30, \cur                  ; clk 3      (1)
    out  _SFR_IO_ADDR(PORTC), r18   ; clk 4      (1) -> PIXEL 158 OUT
    ld   r18, Z                     ; clk 5..6   (2)
    rjmp .+0                        ; clk 7..8   (2)
    nop                             ; clk 9      (1)
    nop                             ; clk 10     (1)
    nop                             ; clk 11     (1)
    nop                             ; clk 12     (1)
    out  _SFR_IO_ADDR(PORTC), r18   ; clk 13     (1) -> PIXEL 159 OUT (+9 clks)
    rjmp .+0                        ; clk 14..15 (2)
    rjmp .+0                        ; clk 16..17 (2)
    rjmp .+0                        ; clk 18..19 (2)
    rjmp .+0                        ; clk 20..21 (2) -> hold pixel 159 for 9 clks exact!
    out  _SFR_IO_ADDR(PORTC), r1    ; clk 22     (1) -> blank to black
.endm

/* ============================================================================
 * Naked Assembly TIMER1_COMPA_vect (15,734.26 Hz NTSC Scanline ISR)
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

    /* 0. Eliminate 0..3 cycle AVR interrupt latency jitter BEFORE dropping SYNC_PORT */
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

    /* 1. Drop SYNC_PORT LOW at identical cycle on ALL 262 lines */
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

    /* VSYNC lines 0..8 */
    call isr_blank_line_c
    jmp  .L_isr_exit

.L_do_hsync:
    /* Blank lines (<49 or >=210): catch 1 UART RX byte at HSYNC midpoint */
    lds  r18, g_uart_isr_catch_en
    tst  r18
    breq .L_hsync_plain
    tst  r25
    brne .L_hsync_uart             ; line >= 256 -> blank
    cpi  r24, 210
    brsh .L_hsync_uart             ; line 210..255 -> blank
    cpi  r24, 49
    brlo .L_hsync_uart             ; line 9..48 -> blank

.L_hsync_plain:
    ldi  r18, 33                   ; ~136 cycles low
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
    andi r20, 15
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
    /* 2. Active-line dispatch (lines 50..209 with g_video_spi_enable != 0) */
    lds  r18, g_video_spi_enable
    tst  r18
    breq .L_blank_path
    tst  r25
    brne .L_blank_path
    cpi  r24, 50                   ; ACTIVE_START_LINE
    brlo .L_blank_path
    cpi  r24, 210                  ; ACTIVE_END_LINE
    brlo .L_active_path

.L_blank_path:
    call isr_blank_line_c
    /* Second UART RX catch before reti on blank lines */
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
    andi r20, 15
    ldi  r30, lo8(g_uart_isr_q)
    ldi  r31, hi8(g_uart_isr_q)
    add  r30, r20
    adc  r31, r1
    st   Z, r19
.L_blank_done:
    jmp  .L_isr_exit

.L_active_path:
    /* ---- CRISP 160x160 16-COLOR 4BPP ACTIVE SCANLINE (lines 50..209) ---- */
    /* Determine whether this line replays g_line_cache (odd 3D lines 61..187 when g_video_double_3d!=0).
     * r22 = 1 for cache replay (NO SPI kick!), 0 for SPI RAM fetch+save. */
    ldi  r22, 0
    lds  r18, g_video_double_3d
    tst  r18
    breq .L_kick_spi
    cpi  r24, 60                   ; 3D viewport start = ACTIVE_START_LINE(50) + VIEW_Y0(10)
    brlo .L_kick_spi
    cpi  r24, 188                  ; 3D viewport end   = 60 + 128
    brsh .L_kick_spi
    sbrs r24, 0                    ; odd scanline -> replay cached row!
    rjmp .L_kick_spi
    ldi  r22, 1
    rjmp .L_do_audio

.L_kick_spi:
    /* Kick SPI byte 0 immediately (TCNT1 ~ 210, finishes long before TCNT1 = 288!) */
    ldi  r24, 0xFF
    out  _SFR_IO_ADDR(SPDR), r24

.L_do_audio:
    /* Feed 15,734.26 Hz Audio PWM inside back porch */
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
    andi r31, 0x03                 ; AUDIO_RING_MASK = 1023
    sts  g_audio_rpos, r30
    sts  g_audio_rpos+1, r31
    rjmp .L_audio_done
.L_audio_mid:
    ldi  r18, 128
    sts  OCR2A, r18
.L_audio_done:

    push r16
    push r17
    push r28
    push r29

    /* Lock to exact TCNT1 == 288 for centered 0-px wobble picture with 23 clks spare! */
    LOCK_TCNT1_260

    /* Branch on r22 (0=SPI fetch+cache, 1=cache replay): equalized 15-clk phase! */
    tst  r22                       ; (1)
    breq .L_spi_go                 ; (1 not taken / 2 taken)
    jmp  .L_cache_stream           ; (3) -> total 5 clks to .L_cache_stream!

.L_spi_go:
    /* --- SPI RAM stream + save into g_line_cache[80] (12 clks -> total 15 clks) --- */
    ldi  r29, hi8(g_pal_hi)        ; (1)
    ldi  r31, hi8(g_pal_lo)        ; (1)
    ldi  r24, 0xFF                 ; (1) SPI dummy byte
    in   r25, _SFR_IO_ADDR(SPDR)   ; (1) byte 0
    out  _SFR_IO_ADDR(SPDR), r24   ; (1) kick byte 1 (clk 0 of 17-clk gap!)
    ldi  r26, lo8(g_line_cache)    ; (1) clk 1
    ldi  r27, hi8(g_line_cache)    ; (1) clk 2
    rjmp .+0                       ; (2) clk 3..4
    rjmp .+0                       ; (2) clk 5..6
    nop                            ; (1) clk 7 -> +10 clks inside macro = 17 clks exact!

    /* Unrolled 80 bytes x 18 clocks = 1,440 clocks exact (160 pixels @ 9 clks/px) */
    PIX4BPP_STREAM r25, r16        /* byte 0 */
    .rept 38
    PIX4BPP_STREAM r16, r17
    PIX4BPP_STREAM r17, r16
    .endr
    PIX4BPP_STREAM    r16, r17     /* byte 77 (kicks byte 79) */
    PIX4BPP_PENULT    r17, r16     /* byte 78 (reads byte 79, NO byte 80 kick!) */
    PIX4BPP_LAST_SAVE r16          /* byte 79 (pixels 158..159) + cache + blank! */
    jmp  .L_active_done

.L_cache_stream:
    /* --- Cached SRAM replay for odd 3D scanlines (10 clks -> total 15 clks EXACT!) --- */
    ldi  r29, hi8(g_pal_hi)        ; (1)
    ldi  r31, hi8(g_pal_lo)        ; (1)
    ldi  r26, lo8(g_line_cache)    ; (1)
    ldi  r27, hi8(g_line_cache)    ; (1)
    ld   r25, X+                   ; (2) byte 0
    rjmp .+0                       ; (2)
    rjmp .+0                       ; (2) -> total 5 + 10 = 15 clks (EXACT phase!)

    PIX4BPP_CACHE r25, r16         /* byte 0 */
    .rept 39
    PIX4BPP_CACHE r16, r17
    PIX4BPP_CACHE r17, r16
    .endr
    PIX4BPP_LAST  r16              /* byte 79 (pixels 158..159) + blank! */

.L_active_done:

    /* Close SPI RAM sequential read cleanly on last active line (209) */
    lds  r24, g_scanline
    cpi  r24, 209
    brne .L_no_spi_end
    sbi  _SFR_IO_ADDR(PORTA), 4    ; SPIRAM_CS high
    in   r18, _SFR_IO_ADDR(SPSR)
    in   r18, _SFR_IO_ADDR(SPDR)
.L_no_spi_end:
    inc  r24
    sts  g_scanline, r24           ; 51..210 (hi byte stays 0)

    pop  r29
    pop  r28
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
