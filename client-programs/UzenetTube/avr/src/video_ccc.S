/*
 * video_ccc.S - Naked ASM TIMER1_COMPA_vect + Cycle-Exact Dual-Mode CCC Kernels
 *               for UzenetTube Build 7 on ATmega644 @ 28.636363 MHz.
 *
 * Both video modes occupy EXACTLY 1,344 active cycles (46.93 us, dead-center in the
 * 52.6 us NTSC active window) with 0-cycle horizontal shift and 0-px edge wobble:
 *
 *   Mode 0 (Color 4x4 CCC):   192x144 (48x36 blocks @ 7.000 cyc/px) + 48 B/line SPI
 *                             -> 192 B/row exact, 6,912 B FB in SPI RAM!
 *   Mode 1 (Hi-Res 8x4 CCC):  224x144 (28x36 blocks @ 6.000 cyc/px) + 42 B/line SPI
 *                             -> 168 B/row exact, 6,048 B FB in SPI RAM!
 *
 * Both kernels use the 4-cycle branch-equalized AVR pixel primitive:
 *   mov r21, bg; sbrc pat, bit; mov r21, fg; out PORTC, r21
 * -> Exact 4.000 cycles for bit=0 and bit=1, plain fg/bg (no XOR), plain MSB-first pat!
 */

#include <avr/io.h>

.section .text

.extern g_scanline
.extern g_video_spi_enable
.extern g_row_mode
.extern g_in_stream_mode
.extern g_jitter_base
.extern g_spi_trash
.extern ccc_row_buf
.extern g_audio_ring
.extern g_audio_rpos
.extern g_uart_isr_catch_en
.extern g_uart_isr_q
.extern g_uart_isr_qh
.extern g_uart_mid0
.extern g_uart_mid1
.extern g_uart_mid2
.extern g_uart_mid_mask
.extern isr_blank_line_c

/*
 * sync_wait_jitter(uint8_t delta) - C-callable 12-nop jitter sled (used by OSD bar).
 */
.global sync_wait_jitter
sync_wait_jitter:
    cpi  r24, 12
    brlo 1f
    ldi  r24, 11
1:
    ldi  r30, lo8(pm(jitter_sled))
    ldi  r31, hi8(pm(jitter_sled))
    add  r30, r24
    adc  r31, r1
    ijmp
jitter_sled:
    nop                    ; delta=0  -> 11 nops
    nop                    ; delta=1  -> 10 nops
    nop                    ; delta=2  -> 9 nops
    nop                    ; delta=3  -> 8 nops
    nop                    ; delta=4  -> 7 nops
    nop                    ; delta=5  -> 6 nops
    nop                    ; delta=6  -> 5 nops
    nop                    ; delta=7  -> 4 nops
    nop                    ; delta=8  -> 3 nops
    nop                    ; delta=9  -> 2 nops
    nop                    ; delta=10 -> 1 nop
    ret                    ; delta=11 -> 0 nops

/*
 * Exact 0-cycle-jitter lock to TCNT1 == 368 (0x0170).
 * Loop is 9 cycles so r18 - 0x70 is always in 0..8; 9-nop sled aligns TCNT1 to
 * EXACTLY 396 at exit -> Pixel 0 hits PORTC at TCNT1 == 408 in ALL 3 kernels!
 * Preserves X (r26:r27), Y (r28:r29), Z (r30:r31), and r1 == 0.
 */
.macro LOCK_TCNT1_368
1:
    lds  r18, TCNT1L         ; (2)
    lds  r21, TCNT1H         ; (2)
    cpi  r18, 0x70           ; (1) lo8(368) = 112
    ldi  r19, 0x01           ; (1) hi8(368) = 1
    cpc  r21, r19            ; (1)
    brlo 1b                  ; (2 taken / 1 exit)
    subi r18, 0x70           ; (1) delta in 0..8
    cpi  r18, 10             ; (1)
    brlo 2f                  ; (2)
    ldi  r18, 9              ; (1)
2:
    movw r22, r30            ; (1) save Z = pat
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
    movw r30, r22            ; (1) restore Z = pat (TCNT1 == 396 exact!)
    ldi  r19, 0xFF           ; (1) restore SPI dummy MOSI byte
.endm

/*
 * 4-cycle branch-equalized pixel primitive (EXACTLY 4 cycles for bit=0 and bit=1!).
 */
.macro PIX4 fg_reg, bg_reg, pat_reg, bit
    mov  r21, \bg_reg              ; (1)
    sbrc \pat_reg, \bit            ; (1 if bit=1, 2 if bit=0 -> skips mov)
    mov  r21, \fg_reg              ; (1 if bit=1, skipped if bit=0)
    out  _SFR_IO_ADDR(PORTC), r21  ; (1) PIXEL OUT
.endm

/* ============================================================================
 * Mode 0 Macro: 2 blocks (8 pixels = 56 cycles @ 7.000 cyc/px) + 2 SPI bytes.
 * Even subrows (0,2): bits 7,6,5,4; Odd subrows (1,3): bits 3,2,1,0.
 * SPI gap: 21 cycles between out SPDR and in SPDR (>= 16 cyc hardware SPI!).
 * ============================================================================ */
.macro CCC_192_PAIR b0, b1, b2, b3, is_last
    /* ---- Block A: 4 pixels (28 cycles) + SPI byte 2k ---- */
    PIX4 r16, r17, r20, \b0        ; (4) Px 0 OUT (+0)
    ld   r22, X+                   ; (2) prefetch Block B fg
    in   r18, _SFR_IO_ADDR(SPDR)   ; (1) read completed SPI byte 2k

    PIX4 r16, r17, r20, \b1        ; (4) Px 1 OUT (+7)
    ld   r23, X+                   ; (2) prefetch Block B bg
    out  _SFR_IO_ADDR(SPDR), r19   ; (1) kick SPI byte 2k+1 (21 cyc before read!)

    PIX4 r16, r17, r20, \b2        ; (4) Px 2 OUT (+14)
    ld   r24, Z+                   ; (2) prefetch Block B pat
    nop                            ; (1)

    PIX4 r16, r17, r20, \b3        ; (4) Px 3 OUT (+21)
    st   Y+, r18                   ; (2) store SPI byte 2k
    nop                            ; (1)

    /* ---- Block B: 4 pixels (28 cycles) + SPI byte 2k+1 ---- */
.if \is_last == 0
    PIX4 r22, r23, r24, \b0        ; (4) Px 4 OUT (+28)
    ld   r16, X+                   ; (2) prefetch next Block A fg
    in   r18, _SFR_IO_ADDR(SPDR)   ; (1) read completed SPI byte 2k+1 (21 cyc!)

    PIX4 r22, r23, r24, \b1        ; (4) Px 5 OUT (+35)
    ld   r17, X+                   ; (2) prefetch next Block A bg
    out  _SFR_IO_ADDR(SPDR), r19   ; (1) kick SPI byte 2k+2 (21 cyc!)

    PIX4 r22, r23, r24, \b2        ; (4) Px 6 OUT (+42)
    ld   r20, Z+                   ; (2) prefetch next Block A pat
    nop                            ; (1)

    PIX4 r22, r23, r24, \b3        ; (4) Px 7 OUT (+49)
    st   Y+, r18                   ; (2) store SPI byte 2k+1
    nop                            ; (1)
.else
    /* Final Block 47 (px 188..191): store 48th SPI byte, NO 49th kick, blank at +7! */
    PIX4 r22, r23, r24, \b0        ; (4) Px 188
    in   r18, _SFR_IO_ADDR(SPDR)   ; (1) read 48th SPI byte
    nop                            ; (1)
    nop                            ; (1)

    PIX4 r22, r23, r24, \b1        ; (4) Px 189
    st   Y+, r18                   ; (2) store 48th SPI byte
    nop                            ; (1)

    PIX4 r22, r23, r24, \b2        ; (4) Px 190
    nop                            ; (1)
    nop                            ; (1)
    nop                            ; (1)

    PIX4 r22, r23, r24, \b3        ; (4) Px 191
    nop                            ; (1)
    nop                            ; (1)
    nop                            ; (1)
    nop                            ; (1)
    nop                            ; (1)
    nop                            ; (1)
    out  _SFR_IO_ADDR(PORTC), r1   ; (1) Blank to black exactly 7 cycles after Px 191
.endif
.endm

/*
 * Mode 0 Mid-Line Constant-Cycle UART RX Slot Macro (EXACT 56 cycles = 8 px @ 7 cyc/px):
 *   op == 0 (PREP):  reads UCSR0A, masks with r14 (0x80 or 0x00), shifts RXC0 -> Carry
 *   op == 1 (CATCH): exact 3-cycle `sbrc r25,0; lds r0, UDR0` (zero jitter!)
 *   op == 2 (STORE): stores r0 to mid_sym (2 cyc + 1 nop)
 */
.macro CCC_192_PAIR_UART b0, b1, b2, b3, op, mid_sym
    PIX4 r16, r17, r20, \b0        ; (4) Px 0 (+0, out @ +3)
    ld   r22, X+                   ; (2)
    in   r18, _SFR_IO_ADDR(SPDR)   ; (1)

    PIX4 r16, r17, r20, \b1        ; (4) Px 1 (+7, out @ +10)
    out  _SFR_IO_ADDR(SPDR), r19   ; (1) kick SPI (19 cyc before read @ +30!)
    ld   r23, X+                   ; (2)

    PIX4 r16, r17, r20, \b2        ; (4) Px 2 (+14, out @ +17)
    ld   r24, Z+                   ; (2)
    mov  r15, r17                  ; (1) Px 3 bg (+20)

    sbrc r20, \b3                  ; (1/2) Px 3 fg (+21..+22)
    mov  r15, r16                  ; (1/0)
    mov  r21, r23                  ; (1) Px 4 bg (+23)
    out  _SFR_IO_ADDR(PORTC), r15  ; (1) Px 3 OUT (+24)

    sbrc r24, \b0                  ; (1/2) Px 4 fg (+25..+26)
    mov  r21, r22                  ; (1/0)
    st   Y+, r18                   ; (2) store Block A SPI (+27..+28)
    mov  r15, r23                  ; (1) Px 5 bg (+29)
    in   r18, _SFR_IO_ADDR(SPDR)   ; (1) read Block B SPI (+30, 19 cyc!)
    out  _SFR_IO_ADDR(PORTC), r21  ; (1) Px 4 OUT (+31)

    sbrc r24, \b1                  ; (1/2) Px 5 fg (+32..+33)
    mov  r15, r22                  ; (1/0)
.if \op == 0
    lds  r0, UCSR0A                ; (2) +34..+35
    and  r0, r14                   ; (1) +36 (0x80 if en & RXC0, else 0)
.elseif \op == 1
    sbrc r25, 0                    ; (1 if bit=1, 3 if bit=0 skipping 2-word lds!)
    lds  r0, UDR0                  ; (2 if bit=1 -> EXACT 3.000 CYCLES!)
.else
    sts  \mid_sym, r0              ; (2) +34..+35
    nop                            ; (1) +36
.endif
    out  _SFR_IO_ADDR(SPDR), r19   ; (1) next SPI kick (+37, 25 cyc before next Pair!)
    out  _SFR_IO_ADDR(PORTC), r15  ; (1) Px 5 OUT (+38)

    mov  r15, r23                  ; (1) Px 7 bg (+39)
    sbrc r24, \b3                  ; (1/2) Px 7 fg (+40..+41)
    mov  r15, r22                  ; (1/0)
    PIX4 r22, r23, r24, \b2        ; (4) Px 6 (+42, out @ +45)

    ld   r16, X+                   ; (2) +46..+47
    ld   r17, X+                   ; (2) +48..+49
    ld   r20, Z+                   ; (2) +50..+51
    out  _SFR_IO_ADDR(PORTC), r15  ; (1) Px 7 OUT (+52)

    st   Y+, r18                   ; (2) +53..+54
.if \op == 0
    lsl  r0                        ; (1) +55: RXC0 -> Carry!
.else
    nop                            ; (1) +55
.endif
.endm

/* Mode 0 Pair with 1-cycle `rol r25` tucked into Px 2's free nop (EXACT 56 cycles!) */
.macro CCC_192_PAIR_ROL b0, b1, b2, b3
    PIX4 r16, r17, r20, \b0
    ld   r22, X+
    in   r18, _SFR_IO_ADDR(SPDR)

    PIX4 r16, r17, r20, \b1
    ld   r23, X+
    out  _SFR_IO_ADDR(SPDR), r19

    PIX4 r16, r17, r20, \b2
    ld   r24, Z+
    rol  r25                       ; (1) shift Carry (RXC0) into r25 bit 0!

    PIX4 r16, r17, r20, \b3
    st   Y+, r18
    nop

    PIX4 r22, r23, r24, \b0
    ld   r16, X+
    in   r18, _SFR_IO_ADDR(SPDR)

    PIX4 r22, r23, r24, \b1
    ld   r17, X+
    out  _SFR_IO_ADDR(SPDR), r19

    PIX4 r22, r23, r24, \b2
    ld   r20, Z+
    nop

    PIX4 r22, r23, r24, \b3
    st   Y+, r18
    nop
.endm

/* ============================================================================
 * Mode 1 Macro A: 2 blocks (16 px = 96 cyc @ 6.000 cyc/px) + 4 SPI bytes (23-cyc gap!).
 * 6 x PAIR4 (24 B) + 8 x PAIR3 (24 B) = 48 B/line x 4 lines = 192 B/row UNIFORM STRIDE!
 * Enables arbitrary per-row mixing of Mode 0 (192x144 4x4) and Mode 1 (224x144 8x4)!
 * ============================================================================ */
.macro CCC_224_PAIR4 prep_uart=0
    /* ---- Block A: 8 pixels (48 cycles) + SPI bytes 4k and 4k+1 ---- */
    PIX4 r16, r17, r20, 7          ; (4) Px 0 (+0)
    in   r18, _SFR_IO_ADDR(SPDR)   ; (1) read SPI byte 4k
    out  _SFR_IO_ADDR(SPDR), r19   ; (1) kick SPI byte 4k+1 (23 cyc before read!)

    PIX4 r16, r17, r20, 6          ; (4) Px 1 (+6)
    st   Y+, r18                   ; (2) store SPI byte 4k

    PIX4 r16, r17, r20, 5          ; (4) Px 2 (+12)
    ld   r22, X+                   ; (2) prefetch Block B fg

    PIX4 r16, r17, r20, 4          ; (4) Px 3 (+18)
    ld   r23, X+                   ; (2) prefetch Block B bg

    PIX4 r16, r17, r20, 3          ; (4) Px 4 (+24)
    in   r18, _SFR_IO_ADDR(SPDR)   ; (1) read SPI byte 4k+1 (23 cyc!)
    out  _SFR_IO_ADDR(SPDR), r19   ; (1) kick SPI byte 4k+2 (23 cyc!)

    PIX4 r16, r17, r20, 2          ; (4) Px 5 (+30)
    st   Y+, r18                   ; (2) store SPI byte 4k+1

    PIX4 r16, r17, r20, 1          ; (4) Px 6 (+36)
    ld   r24, Z+                   ; (2) prefetch Block B pat

    PIX4 r16, r17, r20, 0          ; (4) Px 7 (+42)
    nop                            ; (1)
    nop                            ; (1)

    /* ---- Block B: 8 pixels (48 cycles) + SPI bytes 4k+2 and 4k+3 ---- */
    PIX4 r22, r23, r24, 7          ; (4) Px 8 (+48)
    in   r18, _SFR_IO_ADDR(SPDR)   ; (1) read SPI byte 4k+2 (23 cyc!)
    out  _SFR_IO_ADDR(SPDR), r19   ; (1) kick SPI byte 4k+3 (23 cyc!)

    PIX4 r22, r23, r24, 6          ; (4) Px 9 (+54)
    st   Y+, r18                   ; (2) store SPI byte 4k+2

    PIX4 r22, r23, r24, 5          ; (4) Px 10 (+60)
    ld   r16, X+                   ; (2) prefetch next Block A fg

    PIX4 r22, r23, r24, 4          ; (4) Px 11 (+66)
    ld   r17, X+                   ; (2) prefetch next Block A bg

    PIX4 r22, r23, r24, 3          ; (4) Px 12 (+72)
    in   r18, _SFR_IO_ADDR(SPDR)   ; (1) read SPI byte 4k+3 (23 cyc!)
    out  _SFR_IO_ADDR(SPDR), r19   ; (1) kick SPI byte 4k+4 (23 cyc!)

    PIX4 r22, r23, r24, 2          ; (4) Px 13 (+78)
    st   Y+, r18                   ; (2) store SPI byte 4k+3

    PIX4 r22, r23, r24, 1          ; (4) Px 14 (+84)
    ld   r20, Z+                   ; (2) prefetch next Block A pat

    PIX4 r22, r23, r24, 0          ; (4) Px 15 (+90)
.if \prep_uart != 0
    lds  r0, UCSR0A                ; (2) sample UCSR0A for next PAIR3_CATCH!
.else
    nop                            ; (1)
    nop                            ; (1)
.endif
.endm

/* ============================================================================
 * Mode 1 Macro B: 2 blocks (16 pixels = 96 cycles @ 6.000 cyc/px) + 3 SPI bytes.
 * Optional prep_uart=1 samples UCSR0A at Px 15 (+94..+95) for next PAIR3_CATCH.
 * ============================================================================ */
.macro CCC_224_PAIR is_last, prep_uart=0
    /* ---- Block A: 8 pixels (48 cycles) + SPI bytes 3k and 3k+1 ---- */
    PIX4 r16, r17, r20, 7          ; (4) Px 0 (+0)
    in   r18, _SFR_IO_ADDR(SPDR)   ; (1) read SPI byte 3k
    out  _SFR_IO_ADDR(SPDR), r19   ; (1) kick SPI byte 3k+1 (29 cyc before read!)

    PIX4 r16, r17, r20, 6          ; (4) Px 1 (+6)
    st   Y+, r18                   ; (2) store SPI byte 3k

    PIX4 r16, r17, r20, 5          ; (4) Px 2 (+12)
    ld   r22, X+                   ; (2) prefetch Block B fg

    PIX4 r16, r17, r20, 4          ; (4) Px 3 (+18)
    ld   r23, X+                   ; (2) prefetch Block B bg

    PIX4 r16, r17, r20, 3          ; (4) Px 4 (+24)
    ld   r24, Z+                   ; (2) prefetch Block B pat

    PIX4 r16, r17, r20, 2          ; (4) Px 5 (+30)
    in   r18, _SFR_IO_ADDR(SPDR)   ; (1) read SPI byte 3k+1 (29 cyc!)
    out  _SFR_IO_ADDR(SPDR), r19   ; (1) kick SPI byte 3k+2 (29 cyc!)

    PIX4 r16, r17, r20, 1          ; (4) Px 6 (+36)
    st   Y+, r18                   ; (2) store SPI byte 3k+1

    PIX4 r16, r17, r20, 0          ; (4) Px 7 (+42)
    nop                            ; (1)
    nop                            ; (1)

    /* ---- Block B: 8 pixels (48 cycles) + SPI byte 3k+2 ---- */
.if \is_last == 0
    PIX4 r22, r23, r24, 7          ; (4) Px 8 (+48)
    ld   r16, X+                   ; (2) prefetch next Block A fg

    PIX4 r22, r23, r24, 6          ; (4) Px 9 (+54)
    ld   r17, X+                   ; (2) prefetch next Block A bg

    PIX4 r22, r23, r24, 5          ; (4) Px 10 (+60)
    in   r18, _SFR_IO_ADDR(SPDR)   ; (1) read SPI byte 3k+2 (29 cyc!)
    out  _SFR_IO_ADDR(SPDR), r19   ; (1) kick SPI byte 3k+3 (35 cyc!)

    PIX4 r22, r23, r24, 4          ; (4) Px 11 (+66)
    st   Y+, r18                   ; (2) store SPI byte 3k+2

    PIX4 r22, r23, r24, 3          ; (4) Px 12 (+72)
    ld   r20, Z+                   ; (2) prefetch next Block A pat

    PIX4 r22, r23, r24, 2          ; (4) Px 13 (+78)
    nop                            ; (1)
    nop                            ; (1)

    PIX4 r22, r23, r24, 1          ; (4) Px 14 (+84)
    nop                            ; (1)
    nop                            ; (1)

    PIX4 r22, r23, r24, 0          ; (4) Px 15 (+90)
.if \prep_uart != 0
    lds  r0, UCSR0A                ; (2) sample UCSR0A for next PAIR3_CATCH!
.else
    nop                            ; (1)
    nop                            ; (1)
.endif
.else
    /* Final Block 27 (px 216..223): store 48th SPI byte, NO 49th kick, blank at +6! */
    PIX4 r22, r23, r24, 7          ; (4) Px 216
    nop
    nop

    PIX4 r22, r23, r24, 6          ; (4) Px 217
    nop
    nop

    PIX4 r22, r23, r24, 5          ; (4) Px 218
    in   r18, _SFR_IO_ADDR(SPDR)   ; (1) read 48th SPI byte
    nop                            ; (1)

    PIX4 r22, r23, r24, 4          ; (4) Px 219
    st   Y+, r18                   ; (2) store 48th SPI byte

    PIX4 r22, r23, r24, 3          ; (4) Px 220
    nop
    nop

    PIX4 r22, r23, r24, 2          ; (4) Px 221
    nop
    nop

    PIX4 r22, r23, r24, 1          ; (4) Px 222
    nop
    nop

    PIX4 r22, r23, r24, 0          ; (4) Px 223
    nop
    nop
    nop
    nop
    nop
    out  _SFR_IO_ADDR(PORTC), r1   ; (1) Blank to black exactly 6 cycles after Px 223
.endif
.endm

/* Mode 1 PAIR3 + Constant-Cycle Mid-Line UART Catch (EXACT 96 cycles, 0 jitter!) */
.macro CCC_224_PAIR_CATCH mid_sym
    PIX4 r16, r17, r20, 7          ; (4) Px 0 (+0)
    in   r18, _SFR_IO_ADDR(SPDR)
    out  _SFR_IO_ADDR(SPDR), r19

    PIX4 r16, r17, r20, 6          ; (4) Px 1 (+6)
    st   Y+, r18

    PIX4 r16, r17, r20, 5          ; (4) Px 2 (+12)
    ld   r22, X+

    PIX4 r16, r17, r20, 4          ; (4) Px 3 (+18)
    ld   r23, X+

    PIX4 r16, r17, r20, 3          ; (4) Px 4 (+24)
    ld   r24, Z+

    PIX4 r16, r17, r20, 2          ; (4) Px 5 (+30)
    in   r18, _SFR_IO_ADDR(SPDR)
    out  _SFR_IO_ADDR(SPDR), r19

    PIX4 r16, r17, r20, 1          ; (4) Px 6 (+36)
    st   Y+, r18

    PIX4 r16, r17, r20, 0          ; (4) Px 7 (+42)
    and  r0, r14                   ; (1) +46: mask RXC0 with enable (0x80/0x00)
    lsl  r0                        ; (1) +47: RXC0 -> Carry (preserved to +82!)

    PIX4 r22, r23, r24, 7          ; (4) Px 8 (+48)
    ld   r16, X+

    PIX4 r22, r23, r24, 6          ; (4) Px 9 (+54)
    ld   r17, X+

    PIX4 r22, r23, r24, 5          ; (4) Px 10 (+60)
    in   r18, _SFR_IO_ADDR(SPDR)
    out  _SFR_IO_ADDR(SPDR), r19

    PIX4 r22, r23, r24, 4          ; (4) Px 11 (+66)
    st   Y+, r18

    PIX4 r22, r23, r24, 3          ; (4) Px 12 (+72)
    ld   r20, Z+

    PIX4 r22, r23, r24, 2          ; (4) Px 13 (+78, out @ +81)
    rol  r25                       ; (1) +82: Carry -> r25 bit 0!
    mov  r15, r23                  ; (1) +83: Px 15 bg

    PIX4 r22, r23, r24, 1          ; (4) Px 14 (+84, out @ +87)
    sbrc r24, 0                    ; (1/2) Px 15 fg (+88..+89)
    mov  r15, r22                  ; (1/0)
    sbrc r25, 0                    ; (1 if bit=1, 3 if bit=0 skipping 2-word lds!)
    lds  r0, UDR0                  ; (2 if bit=1 -> EXACT 3.000 CYCLES @ +90..+92!)
    out  _SFR_IO_ADDR(PORTC), r15  ; (1) Px 15 OUT (+93)
    sts  \mid_sym, r0              ; (2) +94..+95
.endm

/* ============================================================================
 * Naked Assembly TIMER1_COMPA_vect (15,734.26 Hz NTSC Scanline ISR)
 * ============================================================================ */
.global TIMER1_COMPA_vect
TIMER1_COMPA_vect:
    /* Push minimal regs before jitter sync + HSYNC so cbi PORTB,0 fires early (~TCNT1=57)
     * at the EXACT SAME CYCLE on all 253 non-VSYNC lines (9..261)! */
    push r0
    in   r0, _SFR_IO_ADDR(SREG)
    push r0
    push r1
    clr  r1
    push r24
    push r25
    push r30
    push r31

    /* 0. Eliminate 0..3 cycle AVR interrupt latency jitter BEFORE touching SYNC_PORT */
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

    /* 1. Drop SYNC_PORT LOW at IDENTICAL cycle (~TCNT1=57) on ALL 262 lines (0..261)!
     *    Guarantees exact 1,752-cyc VSYNC entry, 978-cyc exit, and 0-cycle line transition! */
    cbi  _SFR_IO_ADDR(PORTB), 0
    /* Hide 8 caller-saved register pushes (16 cycles) inside the sync pulse for FREE! */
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

    /* VSYNC lines 0..8: PORTB.0 is ALREADY low (~28 cyc elapsed); delegate to C */
    call isr_blank_line_c
    rjmp .L_isr_exit

.L_do_hsync:
    /* Standard HSYNC pulse (~4.75 us = 136 cycles) at IDENTICAL phase for lines 9..261! */
    /* On blank lines (<40 or >=192) with g_uart_isr_catch_en, catch 1 UART RX byte at midpoint! */
    lds  r18, g_uart_isr_catch_en
    tst  r18
    breq .L_hsync_plain
    tst  r25
    brne .L_hsync_uart             ; line >= 256 -> blank
    cpi  r24, 192
    brsh .L_hsync_uart             ; line 192..255 -> blank
    cpi  r24, 40
    brlo .L_hsync_uart             ; line 9..39 -> blank

.L_hsync_plain:
    ldi  r18, 33                   ; 33*3 = 99 + ~37 overhead = ~136 cycles low!
3:
    dec  r18
    brne 3b
    sbi  _SFR_IO_ADDR(PORTB), 0
    rjmp .L_after_hsync

.L_hsync_uart:
    ldi  r18, 14                   ; ~42 cyc to midpoint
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
    ldi  r30, lo8(g_uart_isr_q)
    ldi  r31, hi8(g_uart_isr_q)
    add  r30, r20
    adc  r31, r1
    st   Z, r19
.L_uart_none:
    ldi  r18, 14                   ; ~42 cyc after midpoint (~136 cycles total HSYNC!)
5:
    dec  r18
    brne 5b
    sbi  _SFR_IO_ADDR(PORTB), 0

.L_after_hsync:
    /* 2. Fast active-line dispatch (lines 46..189 with g_video_spi_enable != 0) */
    lds  r18, g_video_spi_enable
    tst  r18
    breq .L_blank_path
    tst  r25
    brne .L_blank_path
    cpi  r24, 46                   ; ACTIVE_START_LINE
    brlo .L_blank_path
    cpi  r24, 190                  ; ACTIVE_END_LINE
    brlo .L_active_path
.L_blank_path:
    /* Flush any mid-scanline UART bytes left over from active line 189 BEFORE blank catch! */
    lds  r22, g_uart_mid_mask
    tst  r22
    breq .L_blank_no_mid
    rcall .L_flush_mid_to_q
.L_blank_no_mid:
    /* Drain up to 2 UDR0 bytes right after HSYNC on lines 40..45 and 190..191 (exact order!) */
    lds  r18, g_uart_isr_catch_en
    tst  r18
    breq .L_blank_call_c
    rcall .L_drain_udr_to_q
.L_blank_call_c:
    call isr_blank_line_c
    /* Second UART RX catch right before reti on blank lines: zero DOR0 drops! */
    lds  r18, g_uart_isr_catch_en
    tst  r18
    breq .L_blank_done
    rcall .L_drain_udr_to_q
.L_blank_done:
    rjmp .L_isr_exit

.L_active_path:
    /* ---- ACTIVE SCANLINE FAST PATH (lines 46..189) ---- */
    /* Kick SPI byte 0 for next row IMMEDIATELY (finishes >180 cyc before Px 0!) */
    ldi  r19, 0xFF
    out  _SFR_IO_ADDR(SPDR), r19

    /* Flush previous line's mid-scanline UART bytes + drain UDR0 IMMEDIATELY (~TCNT1=225)
     * so worst-case gap from prev-line Catch #2 UCSR0A is <=539 cyc (<640 cyc 2-byte FIFO!) */
    lds  r22, g_uart_mid_mask
    tst  r22
    breq .L_act_no_mid
    rcall .L_flush_mid_to_q
.L_act_no_mid:
    lds  r18, g_uart_isr_catch_en
    tst  r18
    breq .L_act_no_udr
    rcall .L_drain_udr_to_q
.L_act_no_udr:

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
    andi r31, 0x03                 ; AUDIO_RING_MASK = 1023 (0x03FF)
    sts  g_audio_rpos, r30
    sts  g_audio_rpos+1, r31
    rjmp .L_audio_done
.L_audio_mid:
    ldi  r18, 128
    sts  OCR2A, r18
.L_audio_done:

    /* Save callee-saved regs used by unrolled pixel + UART catch kernels */
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29

    clr  r14                       ; r14 = 0x80 if UART catch enabled, else 0x00
    lds  r18, g_uart_isr_catch_en
    tst  r18
    breq .L_act_r14_done
    ldi  r18, 0x80
    mov  r14, r18
.L_act_r14_done:

    /* rel = line - 46; by = rel >> 2 (0..35); sub = rel & 3 (0..3) */
    subi r24, 46
    mov  r25, r24
    lsr  r25
    lsr  r25                       ; r25 = by
    andi r24, 3                    ; r24 = sub

    /* X = &ccc_row_buf[by & 1][0], Y = &ccc_row_buf[(by & 1) ^ 1][0] */
    ldi  r26, lo8(ccc_row_buf)
    ldi  r27, hi8(ccc_row_buf)
    ldi  r28, lo8(ccc_row_buf + 192)
    ldi  r29, hi8(ccc_row_buf + 192)
    sbrs r25, 0
    rjmp .L_xy_ready
    movw r30, r26
    movw r26, r28
    movw r28, r30
.L_xy_ready:

    /* Per-row Mode 0 (192x144 4x4) vs Mode 1 (224x144 8x4) dispatch via g_row_mode[by]! */
    ldi  r30, lo8(g_row_mode)
    ldi  r31, hi8(g_row_mode)
    add  r30, r25
    adc  r31, r1
    ld   r18, Z
    tst  r18
    brne .L_setup_mode1

    /* ---- Mode 0 pointer setup (192 B/row: 96B fg/bg + 48B pat_hi + 48B pat_lo) ---- */
    movw r30, r26
    ldi  r18, 96
    sbrc r24, 1
    ldi  r18, 144
    add  r30, r18
    adc  r31, r1

    cpi  r25, 35                   ; BLOCKS_Y - 1
    brlo .L_m0_spi_ok
    ldi  r28, lo8(g_spi_trash)
    ldi  r29, hi8(g_spi_trash)
    rjmp .L_m0_dispatch
.L_m0_spi_ok:
    ldi  r18, 48
    mul  r24, r18                  ; r0 = sub * 48 (0..144, r1 = 0)
    add  r28, r0
    adc  r29, r1
.L_m0_dispatch:
    sbrs r24, 0
    jmp  .L_kern_192_even
    jmp  .L_kern_192_odd

.L_setup_mode1:
    /* ---- Mode 1 pointer setup (168 B/row: 56B fg/bg + 4x28B pat_r0..3) ---- */
    movw r30, r26
    ldi  r18, 28
    mul  r24, r18                  ; r0 = sub * 28 (0..84, r1 = 0)
    ldi  r18, 56
    add  r0, r18                   ; r0 = 56, 84, 112, 140
    add  r30, r0
    adc  r31, r1

    cpi  r25, 35                   ; BLOCKS_Y - 1
    brlo .L_m1_spi_ok
    ldi  r28, lo8(g_spi_trash)
    ldi  r29, hi8(g_spi_trash)
    jmp  .L_kern_224_8x4
.L_m1_spi_ok:
    ldi  r18, 48
    mul  r24, r18                  ; r0 = sub * 48 (0..144, r1 = 0) -> UNIFORM 192 B/row!
    add  r28, r0
    adc  r29, r1
    jmp  .L_kern_224_8x4

.L_active_done:
    /* Commit 3-bit mid-scanline UART catch mask (flushed at start of next line!) */
    sts  g_uart_mid_mask, r25

    /* Close SPI RAM sequential read cleanly on last active line (189) */
    lds  r24, g_scanline
    cpi  r24, 189
    brne .L_no_spi_end
    sbi  _SFR_IO_ADDR(PORTA), 4    ; SPIRAM_CS high
    in   r18, _SFR_IO_ADDR(SPSR)
    in   r18, _SFR_IO_ADDR(SPDR)
.L_no_spi_end:
    inc  r24
    sts  g_scanline, r24           ; 47..190 (hi byte remains 0)

    pop  r29
    pop  r28
    pop  r17
    pop  r16
    pop  r15
    pop  r14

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

/* Helper: flush up to 3 chronological bytes (g_uart_mid0/1/2) into g_uart_isr_q[256].
 * Entry: r22 = g_uart_mid_mask (non-zero). Clobbers r18..r22, Z. Preserves r24, r25, X, Y. */
.L_flush_mid_to_q:
    sts  g_uart_mid_mask, r1
    lds  r20, g_uart_isr_qh
    sbrs r22, 2
    rjmp 1f
    lds  r19, g_uart_mid0
    ldi  r30, lo8(g_uart_isr_q)
    ldi  r31, hi8(g_uart_isr_q)
    add  r30, r20
    adc  r31, r1
    st   Z, r19
    inc  r20
1:
    sbrs r22, 1
    rjmp 2f
    lds  r19, g_uart_mid1
    ldi  r30, lo8(g_uart_isr_q)
    ldi  r31, hi8(g_uart_isr_q)
    add  r30, r20
    adc  r31, r1
    st   Z, r19
    inc  r20
2:
    sbrs r22, 0
    rjmp 3f
    lds  r19, g_uart_mid2
    ldi  r30, lo8(g_uart_isr_q)
    ldi  r31, hi8(g_uart_isr_q)
    add  r30, r20
    adc  r31, r1
    st   Z, r19
    inc  r20
3:
    sts  g_uart_isr_qh, r20
    ret

/* Helper: drain up to 2 ready bytes from UDR0 into g_uart_isr_q[256].
 * Clobbers r18..r21, Z. Preserves r24, r25, X, Y. */
.L_drain_udr_to_q:
    lds  r18, UCSR0A
    sbrs r18, RXC0
    ret
    lds  r19, UDR0
    lds  r20, g_uart_isr_qh
    ldi  r30, lo8(g_uart_isr_q)
    ldi  r31, hi8(g_uart_isr_q)
    add  r30, r20
    adc  r31, r1
    st   Z, r19
    inc  r20
    lds  r18, UCSR0A
    sbrs r18, RXC0
    rjmp 1f
    lds  r19, UDR0
    ldi  r30, lo8(g_uart_isr_q)
    ldi  r31, hi8(g_uart_isr_q)
    add  r30, r20
    adc  r31, r1
    st   Z, r19
    inc  r20
1:
    sts  g_uart_isr_qh, r20
    ret

/* ============================================================================
 * Unrolled Active-Line Kernels (exact 1,344 active cycles starting at TCNT1=408)
 * Each kernel embeds 3 constant-cycle mid-line UART catches (max gap <= 610 cyc
 * < 640 cyc 2-byte FIFO at 894,886 bps -> lossless active-video UART RX!).
 * ============================================================================ */
.L_kern_192_even:
    clr  r25                       ; 3-bit mid-line UART catch mask
    LOCK_TCNT1_368
    ld   r16, X+
    ld   r17, X+
    ld   r20, Z+
    /* Pairs 0..3, Catch #0 (4..7), Pairs 8..10, Catch #1 (11..14),
     * Pairs 15..18, Catch #2 (19..22), Pair 23 (last): ALL gaps <= 560 cyc (< 640 cyc)! */
    .rept 4
    CCC_192_PAIR 7, 6, 5, 4, 0
    .endr
    CCC_192_PAIR_UART 7, 6, 5, 4, 0, g_uart_mid0
    CCC_192_PAIR_ROL  7, 6, 5, 4
    CCC_192_PAIR_UART 7, 6, 5, 4, 1, g_uart_mid0
    CCC_192_PAIR_UART 7, 6, 5, 4, 2, g_uart_mid0
    .rept 3
    CCC_192_PAIR 7, 6, 5, 4, 0
    .endr
    CCC_192_PAIR_UART 7, 6, 5, 4, 0, g_uart_mid1
    CCC_192_PAIR_ROL  7, 6, 5, 4
    CCC_192_PAIR_UART 7, 6, 5, 4, 1, g_uart_mid1
    CCC_192_PAIR_UART 7, 6, 5, 4, 2, g_uart_mid1
    .rept 4
    CCC_192_PAIR 7, 6, 5, 4, 0
    .endr
    CCC_192_PAIR_UART 7, 6, 5, 4, 0, g_uart_mid2
    CCC_192_PAIR_ROL  7, 6, 5, 4
    CCC_192_PAIR_UART 7, 6, 5, 4, 1, g_uart_mid2
    CCC_192_PAIR_UART 7, 6, 5, 4, 2, g_uart_mid2
    CCC_192_PAIR 7, 6, 5, 4, 1
    jmp  .L_active_done

.L_kern_192_odd:
    clr  r25
    LOCK_TCNT1_368
    ld   r16, X+
    ld   r17, X+
    ld   r20, Z+
    .rept 4
    CCC_192_PAIR 3, 2, 1, 0, 0
    .endr
    CCC_192_PAIR_UART 3, 2, 1, 0, 0, g_uart_mid0
    CCC_192_PAIR_ROL  3, 2, 1, 0
    CCC_192_PAIR_UART 3, 2, 1, 0, 1, g_uart_mid0
    CCC_192_PAIR_UART 3, 2, 1, 0, 2, g_uart_mid0
    .rept 3
    CCC_192_PAIR 3, 2, 1, 0, 0
    .endr
    CCC_192_PAIR_UART 3, 2, 1, 0, 0, g_uart_mid1
    CCC_192_PAIR_ROL  3, 2, 1, 0
    CCC_192_PAIR_UART 3, 2, 1, 0, 1, g_uart_mid1
    CCC_192_PAIR_UART 3, 2, 1, 0, 2, g_uart_mid1
    .rept 4
    CCC_192_PAIR 3, 2, 1, 0, 0
    .endr
    CCC_192_PAIR_UART 3, 2, 1, 0, 0, g_uart_mid2
    CCC_192_PAIR_ROL  3, 2, 1, 0
    CCC_192_PAIR_UART 3, 2, 1, 0, 1, g_uart_mid2
    CCC_192_PAIR_UART 3, 2, 1, 0, 2, g_uart_mid2
    CCC_192_PAIR 3, 2, 1, 0, 1
    jmp  .L_active_done

.L_kern_224_8x4:
    clr  r25
    LOCK_TCNT1_368
    ld   r16, X+
    ld   r17, X+
    ld   r20, Z+
    /* 6 x PAIR4 (24 B) + 8 x PAIR3 (24 B) = 48 B/line exact, interleaved with 3 catches
     * at Pairs 3, 7, 12 -> ALL worst-case gaps <= 572 cyc (< 640 cyc 2-byte FIFO)! */
    CCC_224_PAIR4 0
    CCC_224_PAIR4 0
    CCC_224_PAIR4 1
    CCC_224_PAIR_CATCH g_uart_mid0
    CCC_224_PAIR4 0
    CCC_224_PAIR4 0
    CCC_224_PAIR4 1
    CCC_224_PAIR_CATCH g_uart_mid1
    CCC_224_PAIR 0, 0
    CCC_224_PAIR 0, 0
    CCC_224_PAIR 0, 0
    CCC_224_PAIR 0, 1
    CCC_224_PAIR_CATCH g_uart_mid2
    CCC_224_PAIR 1, 0
    jmp  .L_active_done

/*
 * ccc_render_osd_bar - Compact zero-SRAM bottom-letterbox 64-pixel SPI RAM buffer gauge!
 * 64 px @ 10 cyc/px = 640 active cycles, 2 scanlines tall (1 px == 2 KiB of 120 KiB ring).
 */
.global ccc_render_osd_bar
ccc_render_osd_bar:
    eor  r22, r20          ; r22 = fill_col ^ track_col
    ldi  r18, 0            ; current x = 0
    ldi  r25, 64           ; 64 pixels across compact bar
1:
    cp   r18, r24          ; (1) Carry set if x < fill_px
    sbc  r19, r19          ; (1) 0xFF if x < fill_px else 0x00
    and  r19, r22          ; (1) (fill_col ^ track_col) or 0
    eor  r19, r20          ; (1) fill_col if x < fill_px else track_col
    out  _SFR_IO_ADDR(PORTC), r19  ; (1) PIXEL OUT (exact 10 cycles/px)
    inc  r18               ; (1)
    nop                    ; (1)
    dec  r25               ; (1)
    brne 1b                ; (2 taken / 1 exit) -> exact 10 cycles per pixel!
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    nop
    out  _SFR_IO_ADDR(PORTC), r1   ; blank to black
    ret
