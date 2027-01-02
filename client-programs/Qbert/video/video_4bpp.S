/*
 * video_4bpp.S - SPI-RAM 128x128 over 224 NTSC active lines, 16-Color Bordered
 *                SPI-RAM Double-Buffered Video + 15.7 kHz Audio PWM + Zero-Drop
 *                Inline UART RX Catch on ATmega644 @ 28.636363 MHz.
 *
 * Active window: 128 px @ exact 9.000 cyc/px = 1,152 cycles (centered in 1,344-cyc
 * NTSC active window with crisp side borders).
 *
 * Zero-contention SPI RAM double buffering (128 KiB 23LC1024 on PA4):
 *   - New logical rows: stream 64 packed-4bpp bytes from FB_front + y*64
 *     directly to PORTC via 256B-aligned g_pal_hi[], saving each byte into g_row_io[2*k].
 *   - Repeated rows: display g_row_io[2*k] from SRAM AND simultaneously
 *     write 64 packed bytes from g_row_io[2*k+1] to FB_back + g_wr_row_y*64 if queued!
 *   - Inline branch-free, race-free UART RX poll every 72 cycles (< 80 cyc/byte @ 3.58M!).
 */

#include <avr/io.h>

/* Pack control state into the padding ahead of the aligned lookup pages. */
.section .bss.raster,"aw",@nobits
.balign 256
.macro RASTER_VAR name,bytes
.global \name
.type \name,@object
\name:
.skip \bytes
.size \name,\bytes
.endm
.L_raster_start:
RASTER_VAR g_row_status,128
RASTER_VAR g_row_aux,64
RASTER_VAR g_scanline,2
RASTER_VAR g_video_enable,1
RASTER_VAR g_audio_enable,1
RASTER_VAR g_fb_front_idx,1
RASTER_VAR g_wr_row_ready,1
RASTER_VAR g_wr_row_y,1
RASTER_VAR g_wr_x,1
RASTER_VAR g_wr_len,1
RASTER_VAR g_wr_aux_ready,1
RASTER_VAR g_wr_alt_y,1
RASTER_VAR g_wr_alt_x,1
RASTER_VAR g_wr_alt_len,1
RASTER_VAR g_wr_consumer,1
.if (g_wr_aux_ready-g_wr_row_ready)!=4
.error "SPI queue descriptors must be adjacent four-byte records"
.endif
RASTER_VAR g_uart_rx_head,1
RASTER_VAR g_uart_rx_tail,1
RASTER_VAR g_uart_tx_head,1
RASTER_VAR g_uart_tx_tail,1
RASTER_VAR g_audio_rpos,2
RASTER_VAR g_vblank_flag,1
RASTER_VAR g_vb_start_cnt,1
RASTER_VAR g_frame_counter,2
RASTER_VAR g_audio_ring,1
RASTER_VAR g_cp_receiving,1
RASTER_VAR g_repair_active,1
RASTER_VAR g_repair_limit,1
RASTER_VAR g_display_row,1
RASTER_VAR g_copy_row_ready,1
RASTER_VAR g_aux_enabled,1
RASTER_VAR g_aux_ready,1
RASTER_VAR g_aux_row,1
RASTER_VAR g_aux_candidate,1
RASTER_VAR g_aux_cursor,1
RASTER_VAR g_write_kind,1
RASTER_VAR g_transfer_row,1
RASTER_VAR g_transfer_x,1
RASTER_VAR qbert_scanout_late,1
RASTER_VAR qbert_spi_window_overrun,1
.if (.-.L_raster_start)>256
.error "Raster control state exceeds its page"
.endif
.balign 256
RASTER_VAR g_pal_hi,256
RASTER_VAR g_uart_rx_buf,256
RASTER_VAR g_row_io,128

/* Every logical row is visible. Six of each eight rows repeat, distributing
 * 128 original rows over the same 224-line NTSC window without deleting any.
 * Bit 7 marks a repeat of the preceding read, which also permits a back write. */
.section .progmem.data,"a",@progbits
.global qbert_scanline_map
.type qbert_scanline_map,@object
qbert_scanline_map:
.set logical_row,0
.rept 16
    .byte logical_row,logical_row+128,logical_row+1,logical_row+129
    .byte logical_row+2,logical_row+130,logical_row+3
    .byte logical_row+4,logical_row+132,logical_row+5,logical_row+133
    .byte logical_row+6,logical_row+134,logical_row+7
    .set logical_row,logical_row+8
.endr
.size qbert_scanline_map,.-qbert_scanline_map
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
.extern g_uart_rx_tail
.extern g_uart_tx_head
.extern g_uart_tx_tail
.extern g_cp_receiving
.extern g_row_status
.extern g_repair_active
.extern g_repair_spans
.extern g_display_row
.extern g_copy_row_ready
.extern g_audio_ring
.extern g_audio_rpos
.extern isr_blank_line_c

/* ============================================================================
 * Inline race-free UART RX helper (for HSYNC / back porch / blank lines).
 * Uses r18, r19, r28, r29. Preserves r1 == 0.
 * ============================================================================ */
.macro UART_CATCH_ONCE
    /* Constant 14 cycles, including the no-byte path. r1 is zero. */
    lds  r18, UCSR0A
    lds  r28, g_uart_rx_head
    ldi  r29, hi8(g_uart_rx_buf)
    sbrc r18, RXC0
    lds  r19, UDR0
    st   Y, r19
    lsl  r18
    adc  r28, r1
    sts  g_uart_rx_head, r28
.endm

/* ============================================================================
 * Exact 0-cycle-jitter lock to TCNT1 == 420 (0x01A4) - centers 128px @ 9 cyc/px
 * (1,152 cyc) cleanly in NTSC window, leaving ~192 cyc/active line (384/pair)!
 * ============================================================================ */
.macro LOCK_SCANOUT_420 span=0
1:
    lds  r18, TCNT1L         ; (2)
    lds  r21, TCNT1H         ; (2)
    cpi  r18, 0xA4           ; (1) lo8(420) = 0xA4
    ldi  r19, 0x01           ; (1) hi8(420) = 0x01
    cpc  r21, r19            ; (1)
    brlo 1b                  ; (2 taken / 1 exit)
    subi r18, 0xA4           ; (1) delta in 0..8
    cpi  r18, 10             ; (1)
    brlo 2f                  ; (2)
    ldi  r18, 9              ; (1)
    sts qbert_scanout_late,r18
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
.if \span
    cpi r24,1
.else
    ldi  r19, 0xFF           ; (1) SPI dummy byte
.endif
.endm

/* ============================================================================
 * EVEN SCANLINE 4-BYTE GROUP (8 pixels = 72 cycles @ exact 9.000 cyc/px)
 *   - Reads 4 packed-4bpp bytes from FB_front via SPI (17-cyc SPDR gap >= 16!)
 *   - Saves each byte into g_row_io[2*k] (skipping odd write-back slot via adiw)
 *   - Polls UART RX once per 72 cycles (< 80 cyc/byte @ 3.58 Mbaud!)
 *   - 100% branch-free & race-free (sbrc + 2-word lds = 3 cyc BOTH paths!)
 * ============================================================================ */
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

    sbrc r20, 7                    ; (1 if RXC0=1, 3 if RXC0=0 skips 2-word lds)
    lds  r21, UDR0                 ; (2 if RXC0=1) -> 3 cycles exact!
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
    adc  r28, r1                   ; (1) head += RXC0 (mod 256!)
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
    nop                            ; (1) no extra SPI kick after byte 63!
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

/* ============================================================================
 * ODD SCANLINE 4-BYTE GROUP (8 pixels = 72 cycles @ exact 9.000 cyc/px)
 *   - Reads disp[k] from g_row_io[2*k] and wr[k] from g_row_io[2*k+1]
 *   - Blasts wr[k] to SPDR (writes FB_back if PA4 CS is low, harmless if high!)
 *   - Polls UART RX once per 72 cycles (< 80 cyc/byte @ 3.58 Mbaud!)
 * ============================================================================ */
.macro ODD_BYTE offset,copy
.if \copy==3
    lds r30,g_row_io+2*(\offset)
    in r18,_SFR_IO_ADDR(SPDR)
    out _SFR_IO_ADDR(SPDR),r19
    st X+,r18
.elseif \copy==4
    lds r30,g_row_io+2*(\offset)
    ld r18,X+
    nop
    out _SFR_IO_ADDR(SPDR),r18
.else
    ld r30,X+
    ld r18,X+
    brlo 61f
.if \copy==1
    out _SFR_IO_ADDR(SPDR),r30
.else
    out _SFR_IO_ADDR(SPDR),r18
.endif
61:
.endif
    ld r17,Z
    out _SFR_IO_ADDR(PORTC),r17
.endm
.macro ODD_4B_GROUP offset,copy=0
    ODD_BYTE \offset,\copy
    lds r20,UCSR0A
    swap r30
    ld r17,Z
    cpi r24,\offset+2
    nop
    nop
    out _SFR_IO_ADDR(PORTC),r17
    ODD_BYTE \offset+1,\copy
    sbrc r20,7
    lds r21,UDR0
    swap r30
    ld r17,Z
    cpi r24,\offset+3
    nop
    out _SFR_IO_ADDR(PORTC),r17
    ODD_BYTE \offset+2,\copy
    st Y,r21
    sbrc r20,7
    inc r28
    swap r30
    ld r17,Z
    cpi r24,\offset+4
    out _SFR_IO_ADDR(PORTC),r17
    ODD_BYTE \offset+3,\copy
    swap r30
    ld r17,Z
    cpi r24,\offset+5
    nop
    nop
    nop
    nop
    out _SFR_IO_ADDR(PORTC),r17
.endm

/* One timed writer serves decoded spans, scanout copies, and auxiliary
 * repairs. X selects the source; r0 is its stride (1 or 2). */
.macro ODD_WRITE_BYTE offset
    lds r30,g_row_io+2*(\offset)
    ld r18,X
    brlo 61f
    out _SFR_IO_ADDR(SPDR),r18
61: ld r17,Z
    out _SFR_IO_ADDR(PORTC),r17
.endm
.macro ODD_WRITE_GROUP offset
    ODD_WRITE_BYTE \offset
    lds r20,UCSR0A
    add r26,r0
    swap r30
    ld r17,Z
    cpi r24,\offset+2
    nop
    out _SFR_IO_ADDR(PORTC),r17
    ODD_WRITE_BYTE \offset+1
    sbrc r20,RXC0
    lds r21,UDR0
    add r26,r0
    swap r30
    ld r17,Z
    cpi r24,\offset+3
    out _SFR_IO_ADDR(PORTC),r17
    ODD_WRITE_BYTE \offset+2
    st Y,r21
    add r26,r0
    swap r30
    ld r17,Z
    cpi r24,\offset+4
    nop
    out _SFR_IO_ADDR(PORTC),r17
    ODD_WRITE_BYTE \offset+3
    sbrc r20,RXC0
    inc r28
    add r26,r0
    swap r30
    ld r17,Z
    cpi r24,\offset+5
    nop
    out _SFR_IO_ADDR(PORTC),r17
.endm

/* Drawing commands share the odd staging bytes with row decoding. A
 * readback header proves its request has left TX before decoding starts.
 * With no SPI write pending, use spare pixel slots for UART transmission. */
.macro ODD_TX_GROUP offset
    lds r30,g_row_io+2*(\offset)
    lds r20,UCSR0A
    cp r25,r24
    nop
    ld r17,Z
    out _SFR_IO_ADDR(PORTC),r17
    swap r30
    ld r17,Z
    brne 61f
    andi r20,~(1<<UDRE0)
61: sbrc r20,UDRE0
    sts UDR0,r0
    out _SFR_IO_ADDR(PORTC),r17
    lds r30,g_row_io+2*(\offset+1)
    sbrc r20,UDRE0
    inc r25
    mov r26,r25
    lsl r26
    ld r17,Z
    out _SFR_IO_ADDR(PORTC),r17
    swap r30
    ld r17,Z
    ori r26,1
    sbrc r20,RXC0
    lds r21,UDR0
    nop
    out _SFR_IO_ADDR(PORTC),r17
    lds r30,g_row_io+2*(\offset+2)
    st Y,r21
    sbrc r20,RXC0
    inc r28
    ld r17,Z
    out _SFR_IO_ADDR(PORTC),r17
    swap r30
    ld r17,Z
    andi r26,127
    ld r0,X
    nop
    nop
    out _SFR_IO_ADDR(PORTC),r17
    lds r30,g_row_io+2*(\offset+3)
    ld r17,Z
    .rept 4
    nop
    .endr
    out _SFR_IO_ADDR(PORTC),r17
    swap r30
    ld r17,Z
    .rept 5
    nop
    .endr
    out _SFR_IO_ADDR(PORTC),r17
.endm

/* ============================================================================
 * Helper: send 1 SPI byte (r18) and wait 16 cycles. Clobbers r19.
 * ============================================================================ */
.macro SPI_TX_FAST reg
    out  _SFR_IO_ADDR(SPDR), \reg  ; (1)
    ldi  r19, 5                    ; (1)
90:
    dec  r19                       ; (5)
    brne 90b                       ; (9) -> 1+1+5+9 = 16 cycles!
    nop
    nop                            ; 18 clocks write-to-write: measured SPDR WCOL tail
.endm

/* Service TX inside the existing 72-cycle SPI-header wait. The two UART
 * halves are exactly 16 cycles each; OUT + NOP makes each SPI byte 18.
 * r22:r23 (SPI address), X/Y (scanout/RX), and r1 remain unchanged. */
.macro UART_TX_PREP
    lds r20,UCSR0A                 ; 2
    lds r24,g_uart_tx_tail         ; 2
    lds r25,g_uart_tx_head         ; 2
    cp r24,r25                    ; 1
    brne 81f                      ; 2, or 1 + ANDI
    andi r20,~(1<<UDRE0)          ; 1
81: mov r30,r24                   ; 1
    lsl r30                       ; 1
    ori r30,1                     ; 1
    ldi r31,hi8(g_row_io)          ; 1
    ld r21,Z                      ; 2
    ori r20,(1<<TXC0)             ; 1
.endm
.macro UART_TX_SEND
    sbrc r20,UDRE0                ; 3 including STS, in either case
    sts UCSR0A,r20
    sbrc r20,UDRE0                ; 3 including STS
    sts UDR0,r21
    lsl r20                       ; 1
    lsl r20                       ; 1
    lsl r20                       ; 1: C = original UDRE0
    adc r24,r1                    ; 1
    andi r24,63                   ; 1
    sts g_uart_tx_tail,r24        ; 2
    nop                           ; 1
    nop                           ; 1
    nop                           ; 1
.endm
.macro SPI_TX_QUEUE_FIRST reg
    out _SFR_IO_ADDR(SPDR),\reg
    UART_TX_PREP
    nop
.endm
.macro SPI_TX_QUEUE_SECOND reg
    out _SFR_IO_ADDR(SPDR),\reg
    UART_TX_SEND
    nop
.endm

.macro SPI_TX_RX reg
    out _SFR_IO_ADDR(SPDR),\reg
    UART_CATCH_ONCE
    nop
    nop
    nop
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

    /* Drain control replies before either the HSYNC or VSYNC prologue.
     * All used registers are saved; two catches take a constant 28 cycles. */
    .rept 2
    lds r24,UCSR0A
    lds r30,g_uart_rx_head
    ldi r31,hi8(g_uart_rx_buf)
    sbrc r24,RXC0
    lds r25,UDR0
    st Z,r25
    lsl r24
    adc r30,r1
    sts g_uart_rx_head,r30
    .endr

    /* 0. Cover instruction latency and the bounded UART timer guard. */
    lds  r24, TCNT1L
    lds  r25, TCNT1H
    tst  r25
    brne .L_jitter_late
    cpi  r24, 52
    brlo .L_jitter_late
    lds  r25, g_jitter_base
    cp   r24, r25
    brsh 1f
    sts  g_jitter_base, r24
    mov  r25, r24
1:
    sub  r24, r25
    cpi  r24, 20
    brlo 2f
.L_jitter_late:
    /* A delayed bootstrap IRQ can wrap either the low byte or the timer
     * itself during entry. Neither may train the normal latency baseline. */
    ldi  r24, 19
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
    nop
    nop
    nop
    nop

    /* 1. Drop SYNC_PORT (PB0) LOW at identical cycle (~TCNT1=99) on ALL 262 lines */
    cbi  _SFR_IO_ADDR(PORTB), 0
    push r18
    push r19

    lds  r24, g_scanline
    lds  r25, g_scanline+1
    tst  r25
    brne .L_do_hsync
    cpi  r24, 9
    brsh .L_do_hsync

    /* VSYNC lines 0..8 use matching absolute pulse targets. */
    push r20
    push r21
    push r22
    push r23
    push r26
    push r27
    call isr_blank_line_c
    jmp  .L_isr_exit_nov

.L_do_hsync:
    /* Standard exact 136-cycle HSYNC pulse (zero jitter!) */
    push r28
    push r29
    UART_CATCH_ONCE
    /* Save the remaining registers after RX. This services the FIFO twelve
     * cycles earlier without changing HSYNC width or the scanout lock. */
    push r20
    push r21
    push r22
    push r23
    push r26
    push r27
    /* Reuse all 85 idle clocks for RX and fixed-cost planning.
     * Prefetching outside active lines is read-only; dispatch ignores it. */
    mov r23,r25
    mov r18,r24
    subi r18,26
    ldi r30,lo8(qbert_scanline_map)
    ldi r31,hi8(qbert_scanline_map)
    add r30,r18
    adc r31,r1
    lpm r20,Z
    mov r18,r20
    andi r18,127
    ldi r30,lo8(g_row_status)
    ldi r31,hi8(g_row_status)
    add r30,r18
    adc r31,r1
    ld r22,Z                       /* 18 clocks: row map + front flags */
    UART_CATCH_ONCE                /* 14 clocks, inside the sync delay */

    /* Every selection path takes 52 clocks. Descriptors are four bytes:
     * ready, y, x, length. r21=kind, r25=y, r26=x, r27=length. */
    lds r21,g_wr_consumer
    lsl r21
    lsl r21
    ldi r30,lo8(g_wr_row_ready)
    add r30,r21
    ldi r31,hi8(g_wr_row_ready)
    ld r18,Z
    ldd r25,Z+1
    ldd r26,Z+2
    ldd r27,Z+3
    ori r21,1
    tst r18
    breq .L_plan_no_queue
    .rept 32
    nop
    .endr
    rjmp .L_plan_done
.L_plan_no_queue:
    lds r18,g_aux_ready
    tst r18
    breq .L_plan_no_aux_write
    ldi r21,4
    lds r25,g_aux_row
    ldi r26,0
    ldi r27,64
    .rept 22
    nop
    .endr
    rjmp .L_plan_done
.L_plan_no_aux_write:
    lds r25,g_copy_row_ready
    tst r25
    breq .L_plan_no_copy
    andi r25,127
    ldi r21,2
    mov r30,r25
    lsl r30
    ldi r31,0
    subi r30,lo8(-(g_repair_spans))
    sbci r31,hi8(-(g_repair_spans))
    ld r26,Z                       /* exact previous horizontal coverage */
    ldd r27,Z+1
    sts g_transfer_x,r26
    .rept 9
    nop
    .endr
    rjmp .L_plan_done
.L_plan_no_copy:
    lds r18,g_aux_enabled
    tst r18
    breq .L_plan_disabled
    lds r25,g_aux_candidate
    tst r25
    breq .L_plan_no_candidate
    andi r25,127
    ldi r21,3
    ldi r26,0
    ldi r27,64
    .rept 9
    nop
    .endr
    rjmp .L_plan_done
.L_plan_disabled:
    ldi r21,0
    ldi r26,0
    ldi r27,64
    .rept 13
    nop
    .endr
    rjmp .L_plan_done
.L_plan_no_candidate:
    ldi r21,0
    ldi r26,0
    ldi r27,64
    .rept 9
    nop
    .endr
    rjmp .L_plan_done
.L_plan_done:
    mov r0,r25                     /* 1 clock: selected SPI row */
    sbi  _SFR_IO_ADDR(PORTB), 0
    UART_CATCH_ONCE

    /* This cartridge has no audio stream; retain silent midpoint PWM. */
    ldi r18,128
    sts OCR2A,r18

    /* 3. Active-line dispatch: lines 26..249 (all 128 rows, 96 repeats). */
    lds  r18, g_video_enable
    tst  r18
    breq .L_blank_path
    tst  r23
    brne .L_blank_path
    cpi  r24, 26                   ; ACTIVE_START_LINE = 26
    brlo .L_blank_path
    cpi  r24, 250                  ; ACTIVE_END_LINE   = 250 (224 lines)
    brlo .L_active_path

.L_blank_path:
    call isr_blank_line_c
    UART_CATCH_ONCE
    jmp  .L_isr_exit

.L_spi_main_overrun:
    ldi r18,1
    sts qbert_spi_window_overrun,r18
    rjmp .L_active_spi_free

/* ============================================================================
 * ACTIVE SCANLINE PATH (lines 26..249)
 * ============================================================================ */
.L_active_path:
    sbrs r22,3
    rjmp 77f
    out _SFR_IO_ADDR(PORTC),r1
    jmp .L_blank_path
77: sbic _SFR_IO_ADDR(GPIOR0),0
    rjmp .L_spi_main_overrun
.L_active_spi_free:
    push r16
    push r17
    mov r25,r20
    sbrc r25,7
    jmp .L_odd_line_setup

    /* ---- EVEN LINE SETUP: open SPI RAM READ at FB_front + y * 64 ---- */
    sts g_display_row,r25
    ldi  r18, 64
    mul  r25, r18                  ; r1:r0 = y * 64 (0..8128)
    movw r22, r0                   ; r23:r22 = offset_hi:offset_lo
    clr  r1                        ; MUST restore r1 = 0 after mul!
    lds  r18, g_fb_front_idx
    tst  r18
    breq 1f
    ori  r23, 0x20                 ; FB1 starts at 0x2000 (8192)!
1:
    in   r18, _SFR_IO_ADDR(SPSR)
    in   r18, _SFR_IO_ADDR(SPDR)
    cbi  _SFR_IO_ADDR(PORTA), 4    ; SPIRAM_CS LOW
    ldi  r18, 0x03                 ; SPIRAM_CMD_READ
    SPI_TX_RX r18
    SPI_TX_RX r1         ; addr[23:16] = 0
    SPI_TX_QUEUE_FIRST r23          ; addr[15:8]
    SPI_TX_QUEUE_SECOND r22         ; addr[7:0]
    ldi  r19, 0xFF
    out  _SFR_IO_ADDR(SPDR), r19   ; kick byte 0 early!

    UART_CATCH_ONCE

    ldi  r26, lo8(g_row_io)
    ldi  r27, hi8(g_row_io)
    lds  r28, g_uart_rx_head
    ldi  r29, hi8(g_uart_rx_buf)
    ldi  r31, hi8(g_pal_hi)

    LOCK_SCANOUT_420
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
    sts g_copy_row_ready,r1
    lds r18,g_repair_active
    tst r18
    breq 74f
    lds r25,g_display_row
    lds r19,g_repair_limit
    cp r25,r19
    brsh 74f
    ldi r30,lo8(g_row_status)
    ldi r31,hi8(g_row_status)
    add r30,r25
    adc r31,r1
    ld r18,Z
    andi r18,7
    cpi r18,1
    brne 74f
    ori r25,128
    sts g_copy_row_ready,r25
74:
    sts g_aux_candidate,r1
    lds r18,g_aux_enabled
    tst r18
    breq 74f
    /* Advance only for a line that actually has a repeat slot. Advancing
     * on all 128 reads aliases eight candidates onto non-repeated lines. */
    lds r25,g_display_row
    andi r25,3
    cpi r25,3
    breq 74f
    lds r25,g_aux_cursor
    mov r18,r25
    subi r18,-4
    andi r18,127
    sts g_aux_cursor,r18
    ldi r30,lo8(g_row_status)
    ldi r31,hi8(g_row_status)
    add r30,r25
    adc r31,r1
    ld r18,Z
    andi r18,7
    cpi r18,1
    brne 74f
    ori r25,128
    sts g_aux_candidate,r25
74: jmp .L_active_done

    /* ---- ODD LINE SETUP: display g_row_io[2*k] + optional SPI WRITE to FB_back ---- */
.L_odd_line_setup:
    mov r18,r21
    sts g_write_kind,r18
    tst r18
    brne 77f
    rjmp .L_odd_no_spi_write
77: mov r25,r0
    sts g_transfer_row,r25
    ldi r19,64
    mul r25,r19
    movw r22,r0
    clr r1
    add r22,r26
    adc r23,r1
77: lds r19,g_fb_front_idx
    cpi r18,3
    breq 77f
    ldi r25,1
    eor r19,r25
77: tst r19
    breq 77f
    ori r23,0x20
77:
    in r19,_SFR_IO_ADDR(SPSR)
    in r19,_SFR_IO_ADDR(SPDR)
    cbi _SFR_IO_ADDR(PORTA),4
    cpi r18,3
    breq 77f
    ldi r18,2
    rjmp 78f
77: ldi r18,3
78: SPI_TX_RX r18
    SPI_TX_RX r1
    SPI_TX_QUEUE_FIRST r23
    SPI_TX_QUEUE_SECOND r22
    lds r18,g_write_kind
    cpi r18,3
    brne 77f
    ldi r19,255
    out _SFR_IO_ADDR(SPDR),r19
77: rjmp .L_odd_tx_done
.L_odd_no_spi_write:
    UART_TX_PREP
    UART_TX_SEND
    UART_CATCH_ONCE
    UART_CATCH_ONCE
    nop
    nop
    nop
    nop
.L_odd_tx_done:
    UART_CATCH_ONCE
    mov r24,r27
    lds r18,g_write_kind
77: cpi r18,3
    brne 77f
    jmp .L_odd_aux_read
77: tst r18
    brne 77f
    jmp .L_odd_uart_render
77:
    ldi r26,lo8(g_row_io)
    ldi r27,hi8(g_row_io)
    ldi r19,2
    cpi r18,2
    brne 76f
    lds r19,g_transfer_x
    lsl r19
    add r26,r19
    ldi r19,2
    rjmp 77f
76:
    cpi r18,4
    breq 78f
    cpi r18,5
    breq 78f
    inc r26
    rjmp 77f
78: ldi r26,lo8(g_row_aux)
    ldi r27,hi8(g_row_aux)
    ldi r19,1
77: mov r0,r19
    lds r28,g_uart_rx_head
    ldi r29,hi8(g_uart_rx_buf)
    ldi r31,hi8(g_pal_hi)
    LOCK_SCANOUT_420 1
    .set wr_offset,0
    .rept 16
    ODD_WRITE_GROUP wr_offset
    .set wr_offset,wr_offset+4
    .endr
    .rept 8
    nop
    .endr
    out _SFR_IO_ADDR(PORTC),r1
    jmp .L_odd_render_done
.L_odd_uart_render:
    lds r25,g_uart_tx_tail
    lds r24,g_uart_tx_head
    cp r25,r24
    brlo 78f
    breq 77f
    ldi r24,64
78: lds r18,UCSR0A
    ori r18,1<<TXC0
    sts UCSR0A,r18
77: mov r26,r25
    lsl r26
    ori r26,1
    ldi r27,hi8(g_row_io)
    ld r0,X
    lds r28,g_uart_rx_head
    ldi r29,hi8(g_uart_rx_buf)
    ldi r31,hi8(g_pal_hi)
    LOCK_SCANOUT_420
    .set wr_offset,0
    .rept 16
    ODD_TX_GROUP wr_offset
    .set wr_offset,wr_offset+4
    .endr
    .rept 8
    nop
    .endr
    out _SFR_IO_ADDR(PORTC),r1
    andi r25,63
    sts g_uart_tx_tail,r25
    jmp .L_odd_render_done
.L_odd_aux_read:
    ldi r26,lo8(g_row_aux)
    ldi r27,hi8(g_row_aux)
    lds r28,g_uart_rx_head
    ldi r29,hi8(g_uart_rx_buf)
    ldi r31,hi8(g_pal_hi)
    LOCK_SCANOUT_420
    .set wr_offset,0
    .rept 16
    ODD_4B_GROUP wr_offset,3
    .set wr_offset,wr_offset+4
    .endr
    .rept 8
    nop
    .endr
    out _SFR_IO_ADDR(PORTC),r1
    jmp .L_odd_render_done
.L_odd_render_done:
    /* Wait 6 cycles for final byte 63 SPI shift (already >= 11 cyc since last out SPDR) */
    nop
    nop
    nop
    nop
    nop
    nop
    sbi  _SFR_IO_ADDR(PORTA), 4    ; SPIRAM_CS HIGH (always safe!)
    sts  g_uart_rx_head, r28

    lds r18,g_write_kind
    cpi r18,3
    brne 77f
    lds r18,g_transfer_row
    sts g_aux_row,r18
    ldi r18,1
    sts g_aux_ready,r18
    rjmp 79f
77: cpi r18,4
    brne 77f
    sts g_aux_ready,r1
    lds r25,g_aux_row
    rjmp 78f
77: cpi r18,2
    brne 77f
    lds r25,g_transfer_row
78: ldi r30,lo8(g_row_status)
    ldi r31,hi8(g_row_status)
    add r30,r25
    adc r31,r1
    ld r18,Z
    andi r18,~7
    ori r18,3
    st Z,r18
    rjmp 79f
77: cpi r18,1
    brne 77f
    sts g_wr_row_ready,r1
    ldi r18,1
    sts g_wr_consumer,r18
    rjmp 79f
77: cpi r18,5
    brne 79f
    sts g_wr_aux_ready,r1
    sts g_wr_consumer,r1
79:
    UART_CATCH_ONCE

.L_active_done:
    /* PA7 backpressure before the 256-byte RX ring wraps. One scanline
     * plus the firmware's <=12 in-flight bytes fits in the 48-byte reserve. */
    lds r18,g_cp_receiving
    tst r18
    breq 93f
    lds r18,g_uart_rx_tail
    lds r19,g_uart_rx_head
    sub r18,r19
    subi r18,1
    cpi r18,49
    brlo 94f
    cbi _SFR_IO_ADDR(PORTA),7
    sbi _SFR_IO_ADDR(DDRA),7
    rjmp 93f
94: cbi _SFR_IO_ADDR(DDRA),7
93:
    lds  r24, g_scanline
    inc  r24
    sts  g_scanline, r24           ; 27..250 (hi byte stays 0)

    pop  r17
    pop  r16

.L_isr_exit:
    pop  r27
    pop  r26
    pop  r23
    pop  r22
    pop  r21
    pop  r20
    pop  r29
    pop  r28
    /* Clear both FIFO entries immediately before returning to main code.
     * Use still-saved Z/r18/r19; the restored Y pair must remain untouched.
     * VSYNC uses its original, shorter return path below. */
    .rept 2
    lds r18,UCSR0A
    sbrs r18,RXC0
    rjmp 77f
    ldi r31,hi8(g_uart_rx_buf)
    lds r30,g_uart_rx_head
    lds r19,UDR0
    st Z,r19
    inc r30
    sts g_uart_rx_head,r30
77:
    .endr
    rjmp .L_isr_restore_low
.L_isr_exit_nov:
    pop  r27
    pop  r26
    pop  r23
    pop  r22
    pop  r21
    pop  r20
.L_isr_restore_low:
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


/* Bounded RLE consumer: Z addresses the aligned receive page, X addresses
 * odd staging bytes. Publish ring space after every input byte. UART is
 * serviced every two inputs and after every eight repeated output bytes. */
.global QbertDecodeRow
.type QbertDecodeRow,@function
QbertDecodeRow:
    push r2
    push r3
    push r4
    push r5
    push r6
    push r7
    push r8
    push r9
    push r10
    push r11
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    movw r28,r24
    mov r3,r22
    clr r4
    clr r5
    clr r14
    clr r11
    ldi r24,1
    mov r2,r24
    ld r8,Y
    ldd r9,Y+1
    lds r16,g_uart_rx_tail
    tst r20
    breq 77f
    ldi r26,lo8(g_row_aux)
    ldi r27,hi8(g_row_aux)
    clr r10
    rjmp 78f
77: ldi r26,lo8(g_row_io+1)
    ldi r27,hi8(g_row_io+1)
    mov r10,r2
78:
.L_rle_control:
    rcall .L_rle_get
    brcs .L_rle_bad
    mov r14,r24
    cpi r24,128
    breq .L_rle_end
    andi r24,127
    breq .L_rle_bad
    mov r15,r24
    add r24,r4
    cp r3,r24
    brlo .L_rle_bad
    mov r4,r24
    sbrs r14,7
    rjmp .L_rle_literal
    rcall .L_rle_get
    brcs .L_rle_bad
    mov r17,r24
    or r5,r17
.L_rle_repeat:
    st X+,r17
    add r26,r10
    dec r15
    breq .L_rle_control
    mov r24,r15
    andi r24,7
    brne .L_rle_repeat
    rcall .L_rle_poll
    rjmp .L_rle_repeat
.L_rle_literal:
    rcall .L_rle_get
    brcs .L_rle_bad
    or r5,r24
    st X+,r24
    add r26,r10
    dec r15
    brne .L_rle_literal
    rjmp .L_rle_control
.L_rle_end:
    ldi r24,1
    cp r4,r3
    breq .L_rle_return
.L_rle_bad:
    sts qbert_cp_decode_debug,r4
    sts qbert_cp_decode_debug+1,r14
    sts qbert_cp_decode_debug+2,r8
    clr r24
.L_rle_return:
    sts qbert_cp_row_or,r5
    st Y,r8
    std Y+1,r9
    sts g_uart_rx_tail,r16
    mov r17,r24
    lds r18,UCSR0A
    sbrc r18,RXC0
    call QbertUartPoll
    mov r24,r17
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r11
    pop r10
    pop r9
    pop r8
    pop r7
    pop r6
    pop r5
    pop r4
    pop r3
    pop r2
    ret
.L_rle_poll:
    lds r24,UCSR0A
    sbrs r24,7
    ret
.L_rle_poll_force:
    call QbertUartPoll
    ret
.L_rle_get:
    mov r24,r8
    or r24,r9
    breq .L_rle_get_bad
    inc r11
    sbrc r11,0
    rcall .L_rle_poll
    lds r24,g_uart_rx_head
    cp r16,r24
    brne .L_rle_get_ready
    ldi r24,lo8(60000)
    ldi r25,hi8(60000)
    movw r6,r24
.L_rle_empty:
    rcall .L_rle_poll_force
    sub r6,r2
    sbc r7,r1
    mov r24,r6
    or r24,r7
    breq .L_rle_get_bad
    lds r24,g_uart_rx_head
    cp r16,r24
    breq .L_rle_empty
.L_rle_get_ready:
    mov r30,r16
    ldi r31,hi8(g_uart_rx_buf)
    ld r24,Z
    inc r16
    sub r8,r2
    sbc r9,r1
    sts g_uart_rx_tail,r16
    clc
    ret
.L_rle_get_bad:
    sec
    ret
.size QbertDecodeRow,.-QbertDecodeRow


/* Main-loop UART service. X/Y and all call-saved registers are preserved.
 * Two FIFO reads take at most 28 clocks. The late-line path excludes TX
 * and fits the scanline jitter allowance after its final pending-IRQ check. */
.global QbertUartPoll
.type QbertUartPoll,@function
QbertUartPoll:
    in r18,_SFR_IO_ADDR(SREG)
    cli
    lds r24,TCNT1L
    lds r25,TCNT1H
    sbrs r18,7
    rjmp .L_uart_timer_guard
    sbic _SFR_IO_ADDR(TIFR1),OCF1A
    rjmp .L_uart_return
.L_uart_timer_guard:
    cpi r24,lo8(1764)
    ldi r19,hi8(1764)
    cpc r25,r19
    brsh .L_uart_late_rx
    .rept 2
    lds r20,UCSR0A
    sbrs r20,RXC0
    rjmp 77f
    ldi r31,hi8(g_uart_rx_buf)
    lds r30,g_uart_rx_head
    lds r21,UDR0
    st Z,r21
    inc r30
    sts g_uart_rx_head,r30
77:
    .endr
    cpi r24,lo8(1690)
    ldi r19,hi8(1690)
    cpc r25,r19
    brsh .L_uart_return
    lds r24,g_uart_tx_tail
    lds r25,g_uart_tx_head
    cp r24,r25
    breq .L_uart_return
    lds r20,UCSR0A
    sbrs r20,UDRE0
    rjmp .L_uart_return
    mov r30,r24
    lsl r30
    ori r30,1
    ldi r31,hi8(g_row_io)
    ld r21,Z
    ori r20,1<<TXC0
    sts UCSR0A,r20
    sts UDR0,r21
    inc r24
    andi r24,63
    sts g_uart_tx_tail,r24
    rjmp .L_uart_return
.L_uart_late_rx:
    /* Keep catching one byte at the line tail. Prefetch the ring pointer
     * before the final IRQ-flag check: at most 18 clocks remain afterward,
     * within the scanline jitter compensator's 19-clock allowance. */
    ldi r31,hi8(g_uart_rx_buf)
    lds r30,g_uart_rx_head
    sbrs r18,7
    rjmp 77f
    sbic _SFR_IO_ADDR(TIFR1),OCF1A
    rjmp .L_uart_return
77: lds r20,UCSR0A
    sbrs r20,RXC0
    rjmp .L_uart_return
    lds r21,UDR0
    st Z,r21
    inc r30
    sts g_uart_rx_head,r30
.L_uart_return:
    out _SFR_IO_ADDR(SREG),r18
    ret
.size QbertUartPoll,.-QbertUartPoll
