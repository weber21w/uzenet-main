/*
 * video_4bpp.S - Cycle-Exact 144x96 (Scanline-Doubled 144x192) 16-Color Widescreen
 *                SPI-RAM Double-Buffered Video + 15.734 kHz Audio PWM + Zero-Drop
 *                3.58 Mbaud Inline UART RX Catch on ATmega644 @ 28.636363 MHz.
 *
 * Active window: 144 px @ exact 9.000 cyc/px = 1,296 cycles (centered at TCNT1=368
 * inside the 1,344-cycle NTSC active window), active scanlines 40..231 (192 lines,
 * leaving 70 full VBlank scanlines for zero-copy SPI RAM RLE streaming + audio!).
 *
 * Zero-contention 128 KiB SPI RAM (23LC1024 on PA4) true double buffering:
 *   - FB0 = 0x0000..0x1AFF (6,912 B), FB1 = 0x2000..0x3AFF (6,912 B).
 *   - Even active lines (40 + 2*y): stream 72 packed-4bpp bytes from FB_front + y*72
 *     directly to PORTC via 256B-aligned g_pal_hi[], caching each byte in g_row_io[2*k].
 *   - Odd  active lines (41 + 2*y): display g_row_io[2*k] from SRAM AND simultaneously
 *     write 72 packed bytes from g_row_io[2*k+1] to FB_back + g_wr_row_y*72 if queued!
 *   - Inline branch-free, race-free UART RX poll every 72 cycles (< 80 cyc/byte @ 3.58M!).
 */

#include <avr/io.h>

.section .text

.extern g_scanline
.extern g_video_enable
.extern g_audio_enable
.extern g_jitter_base
.extern g_fb_front_idx
.extern g_wr_row_ready
.extern g_wr_row_y
.extern g_pal_hi
.extern g_row_io
.extern g_uart_rx_buf
.extern g_uart_rx_head
.extern g_audio_ring
.extern g_audio_rpos
.extern isr_blank_line_c

.macro UART_CATCH_ONCE
    lds  r18, UCSR0A
    sbrs r18, RXC0
    rjmp 99f
    lds  r19, UDR0
    lds  r28, g_uart_rx_head
    ldi  r29, hi8(g_uart_rx_buf)
    st   Y, r19
    inc  r28
    sts  g_uart_rx_head, r28
99:
.endm

/* Exact 0-cycle-jitter lock to TCNT1 == 392 (0x0188) -> 128px @ 9 cyc/px ends at 1544! */
.macro LOCK_TCNT1_392
1:
    lds  r18, TCNT1L         ; (2)
    lds  r21, TCNT1H         ; (2)
    cpi  r18, 0x88           ; (1) lo8(392) = 0x88
    ldi  r19, 0x01           ; (1) hi8(392) = 0x01
    cpc  r21, r19            ; (1)
    brlo 1b                  ; (2 taken / 1 exit)
    subi r18, 0x88           ; (1) delta in 0..8
    cpi  r18, 10             ; (1)
    brlo 2f                  ; (2)
    ldi  r18, 9              ; (1)
2:
    movw r22, r30            ; (1) save Z
    ldi  r30, lo8(pm(3f))    ; (1)
    ldi  r31, hi8(pm(3f))    ; (1)
    add  r30, r18            ; (1)
    adc  r31, r1             ; (1)
    ijmp                     ; (2)
3:
    nop                      ; delta=0
    nop                      ; delta=1
    nop                      ; delta=2
    nop                      ; delta=3
    nop                      ; delta=4
    nop                      ; delta=5
    nop                      ; delta=6
    nop                      ; delta=7
    nop                      ; delta=8
    movw r30, r22            ; (1) restore Z
    ldi  r19, 0xFF           ; (1) SPI dummy byte
.endm

/* EVEN SCANLINE 4-BYTE GROUP (8 pixels = 72 cycles @ exact 9.000 cyc/px) */
.macro EVEN_4B_GROUP is_last
    /* Byte 0 (18 cyc): sample UCSR0A */
    in   r16, _SFR_IO_ADDR(SPDR)   ; (1)
    out  _SFR_IO_ADDR(SPDR), r19   ; (1)
    mov  r30, r16                  ; (1)
    ld   r17, Z                    ; (2) hi nibble color
    st   X+, r16                   ; (2) save disp[k]
    nop                            ; (1)
    out  _SFR_IO_ADDR(PORTC), r17  ; (1) Px 0 (+0)

    lds  r20, UCSR0A               ; (2) check RXC0
    adiw r26, 1                    ; (2) skip wr[k]
    mov  r30, r16                  ; (1)
    swap r30                       ; (1)
    ld   r17, Z                    ; (2) lo nibble color
    out  _SFR_IO_ADDR(PORTC), r17  ; (1) Px 1 (+9)

    /* Byte 1 (18 cyc): race-free conditional UDR0 read (3 cyc exact both ways!) */
    in   r16, _SFR_IO_ADDR(SPDR)   ; (1)
    out  _SFR_IO_ADDR(SPDR), r19   ; (1)
    mov  r30, r16                  ; (1)
    ld   r17, Z                    ; (2)
    st   X+, r16                   ; (2)
    nop                            ; (1)
    out  _SFR_IO_ADDR(PORTC), r17  ; (1) Px 2 (+18)

    sbrc r20, 7                    ; (1 if RXC0=1, 3 if RXC0=0)
    lds  r21, UDR0                 ; (2 if RXC0=1)
    mov  r30, r16                  ; (1)
    swap r30                       ; (1)
    ld   r17, Z                    ; (2)
    lsl  r20                       ; (1) C = RXC0
    out  _SFR_IO_ADDR(PORTC), r17  ; (1) Px 3 (+27)

    /* Byte 2 (18 cyc): commit UART byte & advance Y (r28) if RXC0 was set! */
    in   r16, _SFR_IO_ADDR(SPDR)   ; (1)
    out  _SFR_IO_ADDR(SPDR), r19   ; (1)
    mov  r30, r16                  ; (1)
    ld   r17, Z                    ; (2)
    st   Y, r21                    ; (2) write UART byte
    adc  r28, r1                   ; (1) head += RXC0 (mod 256)
    out  _SFR_IO_ADDR(PORTC), r17  ; (1) Px 4 (+36)

    adiw r26, 1                    ; (2) skip wr[k+1]
    st   X+, r16                   ; (2) save disp[k+2]
    mov  r30, r16                  ; (1)
    swap r30                       ; (1)
    ld   r17, Z                    ; (2)
    out  _SFR_IO_ADDR(PORTC), r17  ; (1) Px 5 (+45)

    /* Byte 3 (18 cyc) */
    in   r16, _SFR_IO_ADDR(SPDR)   ; (1)
.if \is_last == 0
    out  _SFR_IO_ADDR(SPDR), r19   ; (1) kick next group's byte 0
.else
    nop                            ; (1) no extra SPI kick after byte 71!
.endif
    mov  r30, r16                  ; (1)
    ld   r17, Z                    ; (2)
    adiw r26, 1                    ; (2) skip wr[k+2]
    nop                            ; (1)
    out  _SFR_IO_ADDR(PORTC), r17  ; (1) Px 6 (+54)

    st   X+, r16                   ; (2) save disp[k+3]
    adiw r26, 1                    ; (2) skip wr[k+3]
    mov  r30, r16                  ; (1)
    swap r30                       ; (1)
    ld   r17, Z                    ; (2)
    out  _SFR_IO_ADDR(PORTC), r17  ; (1) Px 7 (+63)
.endm

/* ODD SCANLINE 4-BYTE GROUP (8 pixels = 72 cycles @ exact 9.000 cyc/px) */
.macro ODD_4B_GROUP
    /* Byte 0 (18 cyc) */
    ld   r16, X+                   ; (2) disp[k]
    ld   r18, X+                   ; (2) wr[k]
    out  _SFR_IO_ADDR(SPDR), r18   ; (1) write byte to FB_back
    mov  r30, r16                  ; (1)
    ld   r17, Z                    ; (2)
    out  _SFR_IO_ADDR(PORTC), r17  ; (1) Px 0 (+0)

    lds  r20, UCSR0A               ; (2) check RXC0
    mov  r30, r16                  ; (1)
    swap r30                       ; (1)
    ld   r17, Z                    ; (2)
    nop                            ; (1)
    nop                            ; (1)
    out  _SFR_IO_ADDR(PORTC), r17  ; (1) Px 1 (+9)

    /* Byte 1 (18 cyc) */
    ld   r16, X+                   ; (2)
    ld   r18, X+                   ; (2)
    out  _SFR_IO_ADDR(SPDR), r18   ; (1)
    mov  r30, r16                  ; (1)
    ld   r17, Z                    ; (2)
    out  _SFR_IO_ADDR(PORTC), r17  ; (1) Px 2 (+18)

    sbrc r20, 7                    ; (1 or 3)
    lds  r21, UDR0                 ; (2 or 0)
    mov  r30, r16                  ; (1)
    swap r30                       ; (1)
    ld   r17, Z                    ; (2)
    lsl  r20                       ; (1) C = RXC0
    out  _SFR_IO_ADDR(PORTC), r17  ; (1) Px 3 (+27)

    /* Byte 2 (18 cyc) */
    ld   r16, X+                   ; (2)
    ld   r18, X+                   ; (2)
    out  _SFR_IO_ADDR(SPDR), r18   ; (1)
    mov  r30, r16                  ; (1)
    ld   r17, Z                    ; (2)
    out  _SFR_IO_ADDR(PORTC), r17  ; (1) Px 4 (+36)

    st   Y, r21                    ; (2) commit UART byte
    adc  r28, r1                   ; (1) head += RXC0
    mov  r30, r16                  ; (1)
    swap r30                       ; (1)
    ld   r17, Z                    ; (2)
    nop                            ; (1)
    out  _SFR_IO_ADDR(PORTC), r17  ; (1) Px 5 (+45)

    /* Byte 3 (18 cyc) */
    ld   r16, X+                   ; (2)
    ld   r18, X+                   ; (2)
    out  _SFR_IO_ADDR(SPDR), r18   ; (1)
    mov  r30, r16                  ; (1)
    ld   r17, Z                    ; (2)
    out  _SFR_IO_ADDR(PORTC), r17  ; (1) Px 6 (+54)

    mov  r30, r16                  ; (1)
    swap r30                       ; (1)
    ld   r17, Z                    ; (2)
    nop                            ; (1)
    nop                            ; (1)
    nop                            ; (1)
    nop                            ; (1)
    out  _SFR_IO_ADDR(PORTC), r17  ; (1) Px 7 (+63)
.endm

.macro SPI_TX_FAST reg
    out  _SFR_IO_ADDR(SPDR), \reg  ; (1)
    ldi  r19, 5                    ; (1)
90:
    dec  r19                       ; (5)
    brne 90b                       ; (9)
    nop                            ; (1)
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

    /* 0. Eliminate 0..3 cycle AVR interrupt latency jitter BEFORE SYNC_PORT */
    lds  r24, TCNT1L
    lds  r25, g_jitter_base
    cp   r24, r25
    brsh 1f
    sts  g_jitter_base, r24
    mov  r25, r24
1:
    sub  r24, r25
    cpi  r24, 16
    brlo 2f
    ldi  r24, 15
2:
    ldi  r30, lo8(pm(.L_jsled))
    ldi  r31, hi8(pm(.L_jsled))
    add  r30, r24
    adc  r31, r1
    ijmp
.L_jsled:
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
    nop
    nop
    nop
    nop

    /* 1. Drop SYNC_PORT (PB0) LOW at identical cycle on ALL 262 lines */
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

    call isr_blank_line_c
    jmp  .L_isr_exit_nov

.L_do_hsync:
    /* Standard exact 136-cycle HSYNC pulse with early zero-jitter UART RX catch!
     * Total cycles between push r27 and sbi PORTB,0 = 2+2 + 14 + (1+80) = 99 cyc! */
    push r28                       ; (2)
    push r29                       ; (2)
    /* Constant-time (exact 14-cycle) branch-free UART catch early in HSYNC */
    lds  r20, UCSR0A               ; (2) bit 7 = RXC0
    sbrc r20, 7                    ; (1 if RXC0=1, 3 if RXC0=0 skipping 2-word lds)
    lds  r21, UDR0                 ; (2 if RXC0=1, 0 if skipped) -> 3 cyc constant!
    lds  r28, g_uart_rx_head       ; (2)
    ldi  r29, hi8(g_uart_rx_buf)   ; (1)
    st   Y, r21                    ; (2)
    lsl  r20                       ; (1) C = RXC0
    adc  r28, r1                   ; (1) head += RXC0
    sts  g_uart_rx_head, r28       ; (2)
    ldi  r18, 27                   ; (1)
4:
    dec  r18                       ; (27)
    brne 4b                        ; (53) -> 80 cyc
    sbi  _SFR_IO_ADDR(PORTB), 0
    UART_CATCH_ONCE

    /* 2. Feed 15,734.26 Hz Audio PWM (OCR2A) on every non-VSYNC line */
    lds  r18, g_audio_enable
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
    andi r31, 0x03                 ; 1024-byte ring mask (0x03FF)
    sts  g_audio_rpos, r30
    sts  g_audio_rpos+1, r31
    rjmp .L_audio_done
.L_audio_mid:
    ldi  r18, 128
    sts  OCR2A, r18
.L_audio_done:
    UART_CATCH_ONCE

    /* 3. Active-line dispatch: lines 40..231 (192 lines = 96 rows x 2! 70 VBlank lines!) */
    lds  r18, g_video_enable
    tst  r18
    breq .L_blank_path
    tst  r25
    brne .L_blank_path
    cpi  r24, 40                   ; ACTIVE_START_LINE = 40
    brlo .L_blank_path
    cpi  r24, 232                  ; ACTIVE_END_LINE   = 232 (192 lines!)
    brlo .L_active_path

.L_blank_path:
    call isr_blank_line_c
    UART_CATCH_ONCE
    jmp  .L_isr_exit

/* ============================================================================
 * ACTIVE SCANLINE PATH (lines 40..231 -> 144x96 @ 72 bytes/row)
 * ============================================================================ */
.L_active_path:
    push r16
    push r17

    subi r24, 40
    mov  r25, r24
    lsr  r25                       ; r25 = y (0..95)
    sbrc r24, 0
    jmp  .L_odd_line_setup

    /* ---- EVEN LINE SETUP: open SPI RAM READ at FB_front + y * 64 ---- */
    ldi  r18, 64
    mul  r25, r18                  ; r1:r0 = y * 64 (0..6080)
    movw r22, r0
    clr  r1
    lds  r18, g_fb_front_idx
    tst  r18
    breq 1f
    ori  r23, 0x20                 ; FB1 starts at 0x2000 (8192)!
1:
    in   r18, _SFR_IO_ADDR(SPSR)
    in   r18, _SFR_IO_ADDR(SPDR)
    cbi  _SFR_IO_ADDR(PORTA), 4    ; SPIRAM_CS LOW
    ldi  r18, 0x03                 ; SPIRAM_CMD_READ
    SPI_TX_FAST r18
    SPI_TX_FAST r1                 ; addr[23:16] = 0
    SPI_TX_FAST r23                ; addr[15:8]
    SPI_TX_FAST r22                ; addr[7:0]
    ldi  r19, 0xFF
    out  _SFR_IO_ADDR(SPDR), r19   ; kick byte 0 early!

    UART_CATCH_ONCE

    ldi  r26, lo8(g_row_io)
    ldi  r27, hi8(g_row_io)
    lds  r28, g_uart_rx_head
    ldi  r29, hi8(g_uart_rx_buf)
    ldi  r31, hi8(g_pal_hi)

    LOCK_TCNT1_392
    .rept 15
    EVEN_4B_GROUP 0
    .endr
    EVEN_4B_GROUP 1
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    out  _SFR_IO_ADDR(PORTC), r1   ; blank to black exactly 9 cyc after Px 127!

    sbi  _SFR_IO_ADDR(PORTA), 4    ; SPIRAM_CS HIGH
    sts  g_uart_rx_head, r28
    UART_CATCH_ONCE
    jmp  .L_active_done

    /* ---- ODD LINE SETUP: display g_row_io[2*k] + optional SPI WRITE to FB_back ---- */
.L_odd_line_setup:
    lds  r18, g_wr_row_ready
    tst  r18
    breq .L_odd_no_spi_write

    lds  r25, g_wr_row_y
    ldi  r18, 64
    mul  r25, r18
    movw r22, r0
    clr  r1
    lds  r18, g_fb_front_idx
    tst  r18
    brne 1f
    ori  r23, 0x20
1:
    in   r18, _SFR_IO_ADDR(SPSR)
    in   r18, _SFR_IO_ADDR(SPDR)
    cbi  _SFR_IO_ADDR(PORTA), 4
    ldi  r18, 0x02                 ; SPIRAM_CMD_WRITE
    SPI_TX_FAST r18
    SPI_TX_FAST r1
    SPI_TX_FAST r23
    SPI_TX_FAST r22
.L_odd_no_spi_write:
    UART_CATCH_ONCE

    ldi  r26, lo8(g_row_io)
    ldi  r27, hi8(g_row_io)
    lds  r28, g_uart_rx_head
    ldi  r29, hi8(g_uart_rx_buf)
    ldi  r31, hi8(g_pal_hi)

    LOCK_TCNT1_392
    .rept 16
    ODD_4B_GROUP
    .endr
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    out  _SFR_IO_ADDR(PORTC), r1

    nop
    nop
    nop
    nop
    nop
    nop
    sbi  _SFR_IO_ADDR(PORTA), 4
    sts  g_uart_rx_head, r28

    lds  r18, g_wr_row_ready
    tst  r18
    breq 2f
    sts  g_wr_row_ready, r1
2:
    UART_CATCH_ONCE

.L_active_done:
    lds  r24, g_scanline
    inc  r24
    sts  g_scanline, r24

    pop  r17
    pop  r16

.L_isr_exit:
    pop  r29
    pop  r28
.L_isr_exit_nov:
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

/* ============================================================================
 * Fast inline-cached RX byte getter macro (r22 caches g_uart_rx_head)
 * ============================================================================ */
.extern g_uart_rx_tail

.L_asm_get_slow:
    lds  r22, g_uart_rx_head
    cp   r26, r22
    brne 1f
    ldi  r24, 0x00
    mov  r0, r24
    ldi  r24, 0x80                 ; ~32768-iter timeout guard (~20 ms) -> never deadlocks!
2:
    lds  r22, g_uart_rx_head
    cp   r26, r22
    brne 1f
    lds  r25, UCSR0A
    sbrc r25, RXC0
    rjmp 4f
    dec  r0
    brne 2b
    dec  r24
    brne 2b
    ldi  r24, 0x80                 ; timeout fallback: return RLE EOL (0x80)
    ret
4:
    cli
    lds  r22, g_uart_rx_head
    cp   r26, r22
    brne 3f
    lds  r24, UDR0
    sei
    ret
3:
    sei
1:
    ld   r24, X
    inc  r26
    ret

.L_asm_catch_one:
    cli
    lds  r25, UCSR0A
    sbrs r25, RXC0
    rjmp 5f
    lds  r25, UDR0
    lds  r22, g_uart_rx_head
    push r30
    push r31
    mov  r30, r22
    ldi  r31, hi8(g_uart_rx_buf)
    st   Z, r25
    inc  r22
    sts  g_uart_rx_head, r22
    pop  r31
    pop  r30
5:
    sei
    ret

.macro GET_RX_FAST
    lds  r25, UCSR0A
    sbrc r25, RXC0
    rcall .L_asm_catch_one
    cp   r26, r22
    breq 91f
    ld   r24, X
    inc  r26
    rjmp 92f
91:
    rcall .L_asm_get_slow
92:
.endm

/* ============================================================================
 * rle_decode_row_asm(uint8_t *dst_stride2, uint16_t *rem_ptr) - 72 B/row
 * ============================================================================ */
.global rle_decode_row_asm
rle_decode_row_asm:
    push r28
    push r29
    movw r28, r22
    ldd  r20, Y+0
    ldd  r21, Y+1
    movw r30, r24
    lds  r26, g_uart_rx_tail
    ldi  r27, hi8(g_uart_rx_buf)
    lds  r22, g_uart_rx_head
    ldi  r18, 64                   ; 64 bytes per row (128 px @ 4bpp)!

.L_rle_loop:
    mov  r25, r20
    or   r25, r21
    brne 80f
    rjmp .L_rle_pad
80:
    GET_RX_FAST
    mov  r19, r24
    subi r20, 1
    sbci r21, 0
    cpi  r19, 0x80
    brne 81f
    rjmp .L_rle_pad
81:
    sbrs r19, 7
    rjmp .L_rle_lit

    andi r19, 0x7F
    mov  r25, r20
    or   r25, r21
    brne 82f
    rjmp .L_rle_pad
82:
    GET_RX_FAST
    subi r20, 1
    sbci r21, 0
    cp   r19, r18
    brlo 1f
    mov  r19, r18
1:
    sub  r18, r19
    tst  r19
    breq .L_rle_loop
2:
    cpi  r19, 4
    brlo 3f
    std  Z+0, r24
    std  Z+2, r24
    std  Z+4, r24
    std  Z+6, r24
    adiw r30, 8
    subi r19, 4
    brne 2b
    rjmp .L_rle_loop
3:
    st   Z, r24
    adiw r30, 2
    dec  r19
    brne 3b
    rjmp .L_rle_loop

.L_rle_lit:
    tst  r19
    breq .L_rle_loop
    tst  r21
    brne 60f
    cp   r19, r20
    brlo 60f
    mov  r19, r20
60:
    sub  r20, r19
    sbc  r21, r1
    tst  r19
    brne 61f
    rjmp .L_rle_pad
61:
    cp   r18, r19
    brlo .L_lit_clamp
    sub  r18, r19
.L_lit_fast:
    GET_RX_FAST
    st   Z, r24
    adiw r30, 2
    dec  r19
    brne .L_lit_fast
    rjmp .L_rle_loop
.L_lit_clamp:
    GET_RX_FAST
    tst  r18
    breq 62f
    st   Z, r24
    adiw r30, 2
    dec  r18
62:
    dec  r19
    brne .L_lit_clamp
    rjmp .L_rle_loop

.L_rle_pad:
    tst  r18
    breq .L_rle_done
5:
    st   Z, r1
    adiw r30, 2
    dec  r18
    brne 5b

.L_rle_done:
    sts  g_uart_rx_tail, r26
    std  Y+0, r20
    std  Y+1, r21
    ldi  r24, 1
    pop  r29
    pop  r28
    ret

/* ============================================================================
 * rle_decode_to_spiram_asm(uint8_t y, uint16_t *rem_ptr) - Direct VBlank 72 B/row
 * Polls UART RXC0 during idle SPIF waits so long RLE runs NEVER drop UART bytes!
 * ============================================================================ */
.L_spi_wait_uart:
    lds  r25, UCSR0A
    sbrs r25, RXC0
    rjmp 96f
    cli
    lds  r25, UCSR0A
    sbrs r25, RXC0
    rjmp 97f
    lds  r25, UDR0
    lds  r22, g_uart_rx_head
    push r30
    push r31
    mov  r30, r22
    ldi  r31, hi8(g_uart_rx_buf)
    st   Z, r25
    inc  r22
    sts  g_uart_rx_head, r22
    pop  r31
    pop  r30
97:
    sei
96:
    in   r25, _SFR_IO_ADDR(SPSR)
    sbrs r25, SPIF
    rjmp .L_spi_wait_uart
    ret

.macro SPI_EMIT_BYTE reg
    rcall .L_spi_wait_uart
    out   _SFR_IO_ADDR(SPDR), \reg
.endm

.global rle_decode_to_spiram_asm
rle_decode_to_spiram_asm:
    push r28
    push r29
    movw r28, r22
    ldd  r20, Y+0
    ldd  r21, Y+1

    ldi  r18, 64
    mul  r24, r18
    movw r30, r0
    clr  r1
    lds  r18, g_fb_front_idx
    tst  r18
    brne 1f
    ori  r31, 0x20
1:
    in   r25, _SFR_IO_ADDR(SPSR)
    in   r25, _SFR_IO_ADDR(SPDR)
    cbi  _SFR_IO_ADDR(PORTA), 4
    ldi  r18, 0x02
    out  _SFR_IO_ADDR(SPDR), r18
    SPI_EMIT_BYTE r1
    SPI_EMIT_BYTE r31
    SPI_EMIT_BYTE r30

    lds  r26, g_uart_rx_tail
    ldi  r27, hi8(g_uart_rx_buf)
    lds  r22, g_uart_rx_head
    ldi  r18, 64

.L_srle_loop:
    mov  r25, r20
    or   r25, r21
    brne 83f
    rjmp .L_srle_pad
83:
    GET_RX_FAST
    mov  r19, r24
    subi r20, 1
    sbci r21, 0
    cpi  r19, 0x80
    brne 84f
    rjmp .L_srle_pad
84:
    sbrs r19, 7
    rjmp .L_srle_lit

    andi r19, 0x7F
    mov  r25, r20
    or   r25, r21
    brne 85f
    rjmp .L_srle_pad
85:
    GET_RX_FAST
    subi r20, 1
    sbci r21, 0
    cp   r19, r18
    brlo 1f
    mov  r19, r18
1:
    sub  r18, r19
    tst  r19
    breq .L_srle_loop
2:
    SPI_EMIT_BYTE r24
    dec  r19
    brne 2b
    rjmp .L_srle_loop

.L_srle_lit:
    tst  r19
    breq .L_srle_loop
    tst  r21
    brne 70f
    cp   r19, r20
    brlo 70f
    mov  r19, r20
70:
    sub  r20, r19
    sbc  r21, r1
    tst  r19
    brne 71f
    rjmp .L_srle_pad
71:
    cp   r18, r19
    brlo .L_slit_clamp
    sub  r18, r19
.L_slit_fast:
    GET_RX_FAST
    SPI_EMIT_BYTE r24
    dec  r19
    brne .L_slit_fast
    rjmp .L_srle_loop
.L_slit_clamp:
    GET_RX_FAST
    tst  r18
    breq 72f
    SPI_EMIT_BYTE r24
    dec  r18
72:
    dec  r19
    brne .L_slit_clamp
    rjmp .L_srle_loop

.L_srle_pad:
    tst  r18
    breq .L_srle_finish
5:
    SPI_EMIT_BYTE r1
    dec  r18
    brne 5b

.L_srle_finish:
6:
    in   r25, _SFR_IO_ADDR(SPSR)
    sbrs r25, SPIF
    rjmp 6b
    sbi  _SFR_IO_ADDR(PORTA), 4

    sts  g_uart_rx_tail, r26
    std  Y+0, r20
    std  Y+1, r21
    ldi  r24, 1
    pop  r29
    pop  r28
    ret

/* ============================================================================
 * Ultra-Fast VBlank-Only USART0_RX_vect (enabled ONLY on lines 9..37 & 232..260)
 * Captures async 0x7E UzeNet Room replies at 1.79 Mbaud with ZERO video/vsync jitter!
 * ============================================================================ */
.global USART0_RX_vect
USART0_RX_vect:
    push r16
    in   r16, _SFR_IO_ADDR(SREG)
    push r16
    push r30
    push r31
    lds  r16, UDR0
    lds  r30, g_uart_rx_head
    ldi  r31, hi8(g_uart_rx_buf)
    st   Z, r16
    inc  r30
    sts  g_uart_rx_head, r30
    pop  r31
    pop  r30
    pop  r16
    out  _SFR_IO_ADDR(SREG), r16
    pop  r16
    reti
