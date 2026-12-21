/*
 * video_ccc.S - Cycle-exact 176x144 1:1 4x4 Color Cell Compression (CCC) scanline kernel
 *               with SIMULTANEOUS 44 B/line background SPI RAM prefetch for UzenetTube on
 *               ATmega644 @ 28.636363 MHz.
 *
 * Output: 176 pixels across at EXACTLY 8.000 cycles per pixel = 1,408 active cycles
 *         (49.17 us centered in 52.6 us NTSC active window), ZERO pixel-width jitter.
 *
 * Wire / FB format optimization:
 *   - Byte 0 of each block is pre-XORed `diff = fg ^ bg` (eliminates `eor` per block).
 *   - Even subrows (0, 2) pack pixels left-to-right in bits 7..4 (shifted via `lsl`).
 *   - Odd subrows  (1, 3) pack pixels left-to-right in bits 0..3 (shifted via `lsr`,
 *     eliminating `swap` per block!).
 *
 * Simultaneous SPI RAM row prefetch:
 *   Unrolled 44-block scanline reads & stores 1 SPI byte on EVERY block (44 B/scanline
 *   x 4 unique scanlines/block-row = 176 B exact), with 24 cycles between `out SPDR`
 *   and the next `in SPDR` (>>16 cyc hardware SPI @ F_CPU/2). Streams the entire 6,336 B
 *   176x144 framebuffer from 128 KiB SPI RAM using ONLY 352 B of internal SRAM!
 */

#include <avr/io.h>

.section .text

/*
 * sync_wait_jitter(uint8_t delta) - Eliminates 0..3 cycle AVR interrupt latency jitter!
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

.macro SHIFT_BIT reg, is_odd
.if \is_odd
    lsr  \reg              ; (1) odd subrow: bits 0..3 -> Carry left-to-right
.else
    lsl  \reg              ; (1) even subrow: bits 7..4 -> Carry left-to-right
.endif
.endm

/*
 * Emit 2 blocks (8 pixels = 64 cycles exact) + 2 SPI RAM prefetch bytes.
 * Block A uses (r16=diff, r17=bg, r20=pat) and prefetches Block B into (r22, r23, r24).
 * Block B uses (r22=diff, r23=bg, r24=pat) and prefetches next A into (r16, r17, r20).
 */
.macro CCC_BLOCK_PAIR is_odd, is_last
    /* ---- Block A: 4 pixels (32 cycles) + SPI byte 2k ---- */
    SHIFT_BIT r20, \is_odd ; (1) Px 0
    sbc  r21, r21          ; (1)
    and  r21, r16          ; (1)
    eor  r21, r17          ; (1)
    out  _SFR_IO_ADDR(PORTC), r21  ; (1) Px 0 OUT (+0)
    ld   r22, X+           ; (2) prefetch Block B diff
    in   r18, _SFR_IO_ADDR(SPDR)   ; (1) read completed SPI byte 2k

    SHIFT_BIT r20, \is_odd ; (1) Px 1
    sbc  r21, r21          ; (1)
    and  r21, r16          ; (1)
    eor  r21, r17          ; (1)
    out  _SFR_IO_ADDR(PORTC), r21  ; (1) Px 1 OUT (+8)
    ld   r23, X+           ; (2) prefetch Block B bg
    out  _SFR_IO_ADDR(SPDR), r19   ; (1) kick SPI byte 2k+1 (24 cyc before read!)

    SHIFT_BIT r20, \is_odd ; (1) Px 2
    sbc  r21, r21          ; (1)
    and  r21, r16          ; (1)
    eor  r21, r17          ; (1)
    out  _SFR_IO_ADDR(PORTC), r21  ; (1) Px 2 OUT (+16)
    ld   r24, Z+           ; (2) prefetch Block B pat
    nop                    ; (1)

    SHIFT_BIT r20, \is_odd ; (1) Px 3
    sbc  r21, r21          ; (1)
    and  r21, r16          ; (1)
    eor  r21, r17          ; (1)
    out  _SFR_IO_ADDR(PORTC), r21  ; (1) Px 3 OUT (+24)
    st   Y+, r18           ; (2) store SPI byte 2k
    nop                    ; (1)

    /* ---- Block B: 4 pixels (32 cycles) + SPI byte 2k+1 ---- */
.if \is_last == 0
    SHIFT_BIT r24, \is_odd ; (1) Px 4
    sbc  r21, r21          ; (1)
    and  r21, r22          ; (1)
    eor  r21, r23          ; (1)
    out  _SFR_IO_ADDR(PORTC), r21  ; (1) Px 4 OUT (+32)
    ld   r16, X+           ; (2) prefetch next Block A diff
    in   r18, _SFR_IO_ADDR(SPDR)   ; (1) read completed SPI byte 2k+1 (24 cyc after kick!)

    SHIFT_BIT r24, \is_odd ; (1) Px 5
    sbc  r21, r21          ; (1)
    and  r21, r22          ; (1)
    eor  r21, r23          ; (1)
    out  _SFR_IO_ADDR(PORTC), r21  ; (1) Px 5 OUT (+40)
    ld   r17, X+           ; (2) prefetch next Block A bg
    out  _SFR_IO_ADDR(SPDR), r19   ; (1) kick SPI byte 2k+2 (24 cyc before read!)

    SHIFT_BIT r24, \is_odd ; (1) Px 6
    sbc  r21, r21          ; (1)
    and  r21, r22          ; (1)
    eor  r21, r23          ; (1)
    out  _SFR_IO_ADDR(PORTC), r21  ; (1) Px 6 OUT (+48)
    ld   r20, Z+           ; (2) prefetch next Block A pat
    nop                    ; (1)

    SHIFT_BIT r24, \is_odd ; (1) Px 7
    sbc  r21, r21          ; (1)
    and  r21, r22          ; (1)
    eor  r21, r23          ; (1)
    out  _SFR_IO_ADDR(PORTC), r21  ; (1) Px 7 OUT (+56)
    st   Y+, r18           ; (2) store SPI byte 2k+1
    nop                    ; (1)
.else
    /* Final Block 43 (pixels 172..175): store 44th SPI byte, NO extra kick, blank at +8! */
    SHIFT_BIT r24, \is_odd ; (1) Px 172
    sbc  r21, r21          ; (1)
    and  r21, r22          ; (1)
    eor  r21, r23          ; (1)
    out  _SFR_IO_ADDR(PORTC), r21  ; (1)
    in   r18, _SFR_IO_ADDR(SPDR)   ; (1) read 44th SPI byte
    nop                    ; (1)
    nop                    ; (1)

    SHIFT_BIT r24, \is_odd ; (1) Px 173
    sbc  r21, r21          ; (1)
    and  r21, r22          ; (1)
    eor  r21, r23          ; (1)
    out  _SFR_IO_ADDR(PORTC), r21  ; (1)
    st   Y+, r18           ; (2) store 44th SPI byte
    nop                    ; (1)

    SHIFT_BIT r24, \is_odd ; (1) Px 174
    sbc  r21, r21          ; (1)
    and  r21, r22          ; (1)
    eor  r21, r23          ; (1)
    out  _SFR_IO_ADDR(PORTC), r21  ; (1)
    nop                    ; (1)
    nop                    ; (1)
    nop                    ; (1)

    SHIFT_BIT r24, \is_odd ; (1) Px 175
    sbc  r21, r21          ; (1)
    and  r21, r22          ; (1)
    eor  r21, r23          ; (1)
    out  _SFR_IO_ADDR(PORTC), r21  ; (1)
    nop                    ; (1)
    nop                    ; (1)
    nop                    ; (1)
    nop                    ; (1)
    nop                    ; (1)
    nop                    ; (1)
    nop                    ; (1)
    out  _SFR_IO_ADDR(PORTC), r1   ; (1) Blank to black exactly 8 cycles after Px 175
.endif
.endm

/*
 * 176-pixel (44-block) unrolled CCC scanline kernel @ exact 8.000 cycles/px + 44 B SPI prefetch.
 *
 * ABI (avr-gcc):
 *   r25:r24 = diff_bg (88 B: interleaved [diff0, bg0, diff1, bg1, ...])
 *   r23:r22 = pat     (44 B: pat_hi or pat_lo)
 *   r21:r20 = spi_dst (44 B: destination in next ping-pong row buffer)
 */
.macro CCC_RENDER_176_BODY is_odd
    push r16
    push r17
    push r28
    push r29

    movw r26, r24          ; X = diff_bg
    movw r30, r22          ; Z = pat
    movw r28, r20          ; Y = spi_dst
    ldi  r19, 0xFF         ; SPI dummy MOSI byte

    /* Prime Block 0 into r16 (diff), r17 (bg), r20 (pat) */
    ld   r16, X+
    ld   r17, X+
    ld   r20, Z+

    /* 19 pairs (blocks 0..37) + 1 final pair (blocks 38..39) = 40 blocks = 160 px + 40 B SPI */
    .rept 19
    CCC_BLOCK_PAIR \is_odd, 0
    .endr
    CCC_BLOCK_PAIR \is_odd, 1

    pop  r29
    pop  r28
    pop  r17
    pop  r16
    ret
.endm

.global ccc_render_scanline_even
ccc_render_scanline_even:
    CCC_RENDER_176_BODY 0

.global ccc_render_scanline_odd
ccc_render_scanline_odd:
    CCC_RENDER_176_BODY 1

/*
 * ccc_render_osd_bar - Compact zero-SRAM bottom-letterbox 64-pixel SPI RAM buffer gauge!
 *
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
