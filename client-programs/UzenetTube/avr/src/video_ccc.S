/*
 * video_ccc.S - Cycle-exact 160x88 4x4 Color Cell Compression (CCC) scanline kernel
 *               with SIMULTANEOUS background SPI RAM prefetch for UzenetTube on
 *               ATmega644 @ 28.636363 MHz.
 *
 * Output: 160 pixels across at EXACTLY 8.000 cycles per pixel = 1,280 active cycles
 *         (44.70 us centered in 52.6 us NTSC active window), ZERO pixel-width jitter.
 *
 * Simultaneous SPI RAM row prefetch:
 *   Each 2-block (8-pixel, 64-cycle) ping-pong iteration reads 1 byte from SPDR,
 *   stores it into `spi_dst` (the OTHER ping-pong row buffer), and kicks the next
 *   SPI transfer (`out SPDR, 0xFF`) with 40 cycles between kick and read (>>16 cyc
 *   hardware SPI @ F_CPU/2). Across 20 block-pairs per scanline x 8 scanlines per
 *   block-row = 160 bytes exact, streaming the entire 3,520 B 160x88 framebuffer
 *   from 128 KiB SPI RAM with ONLY 320 B of internal SRAM!
 *
 * C prototypes:
 *   void sync_wait_jitter(uint8_t base_tcnt);
 *   void ccc_render_scanline_even(const uint8_t *fg_bg, const uint8_t *pat, uint8_t *spi_dst);
 *   void ccc_render_scanline_odd (const uint8_t *fg_bg, const uint8_t *pat, uint8_t *spi_dst);
 *   void ccc_render_osd_bar(uint8_t fill_px, uint8_t fill_col, uint8_t track_col);
 */

#include <avr/io.h>

.section .text

/*
 * sync_wait_jitter(uint8_t delta) - Eliminates 0..3 cycle AVR interrupt latency jitter!
 *
 * Caller passes `delta = (uint8_t)(TCNT1L - min_tcnt)` clamped to 0..6.
 * Executes (6 - delta) nops via computed `ijmp` so every scanline exits on the
 * EXACT same hardware TCNT1 clock cycle -> razor-straight vertical edges!
 *
 * ABI: r24 = delta (0..6)
 */
.global sync_wait_jitter
sync_wait_jitter:
    cpi  r24, 16
    brlo 1f
    ldi  r24, 15
1:
    ldi  r30, lo8(pm(jitter_sled))
    ldi  r31, hi8(pm(jitter_sled))
    add  r30, r24
    adc  r31, r1
    ijmp
jitter_sled:
    nop                    ; delta=0  -> 15 nops
    nop                    ; delta=1  -> 14 nops
    nop                    ; delta=2  -> 13 nops
    nop                    ; delta=3  -> 12 nops
    nop                    ; delta=4  -> 11 nops
    nop                    ; delta=5  -> 10 nops
    nop                    ; delta=6  -> 9 nops
    nop                    ; delta=7  -> 8 nops
    nop                    ; delta=8  -> 7 nops
    nop                    ; delta=9  -> 6 nops
    nop                    ; delta=10 -> 5 nops
    nop                    ; delta=11 -> 4 nops
    nop                    ; delta=12 -> 3 nops
    nop                    ; delta=13 -> 2 nops
    nop                    ; delta=14 -> 1 nop
    ret                    ; delta=15 -> 0 nops

/*
 * 160-pixel (40-block) CCC scanline kernel @ exact 8.000 cycles/pixel + 20 B SPI prefetch.
 *
 * ABI (avr-gcc):
 *   r25:r24 = fg_bg   (80 B: interleaved [fg0, bg0, fg1, bg1, ...])
 *   r23:r22 = pat     (40 B: pat_hi or pat_lo)
 *   r21:r20 = spi_dst (20 B: destination in next ping-pong row buffer)
 *
 * Precondition: caller wrote SPDR = 0xFF at least 16 cycles prior so byte 0 is ready.
 */
.macro CCC_RENDER_160_BODY is_odd
    push r16
    push r17
    push r28
    push r29

    /* X = fg_bg, Z = pat, Y = spi_dst */
    movw r26, r24          ; X = fg_bg
    movw r30, r22          ; Z = pat
    movw r28, r20          ; Y = spi_dst
    ldi  r19, 0xFF         ; SPI dummy MOSI byte

    /* Prime Block 0 into r16 (diff), r17 (bg), r20 (pat) */
    ld   r16, X+           ; fg[0]
    ld   r17, X+           ; bg[0]
    ld   r20, Z+           ; pat[0]
    eor  r16, r17          ; diff[0] = fg[0] ^ bg[0]
.if \is_odd
    swap r20               ; odd subrow: lower nibble -> bits 7..4
.else
    nop
.endif

    ldi  r25, 19           ; 19 x 2 blocks (38 blocks) + 2 epilogue blocks = 40 blocks (160 px)

1:  /* ---- 64-cycle 2-block ping-pong (exact 8.000 cycles/px + 1 SPI byte) ---- */
    /* Block A: Pixel 0 (OUT @ +0) */
    lsl  r20               ; (1)
    sbc  r21, r21          ; (1)
    and  r21, r16          ; (1)
    eor  r21, r17          ; (1)
    out  _SFR_IO_ADDR(PORTC), r21  ; (1) Px 0 OUT
    ld   r22, X+           ; (2) prefetch Block B fg
    in   r18, _SFR_IO_ADDR(SPDR)   ; (1) read completed SPI byte

    /* Block A: Pixel 1 (OUT @ +8) */
    lsl  r20               ; (1)
    sbc  r21, r21          ; (1)
    and  r21, r16          ; (1)
    eor  r21, r17          ; (1)
    out  _SFR_IO_ADDR(PORTC), r21  ; (1) Px 1 OUT
    ld   r23, X+           ; (2) prefetch Block B bg
    eor  r22, r23          ; (1) Block B diff = fg ^ bg

    /* Block A: Pixel 2 (OUT @ +16) */
    lsl  r20               ; (1)
    sbc  r21, r21          ; (1)
    and  r21, r16          ; (1)
    eor  r21, r17          ; (1)
    out  _SFR_IO_ADDR(PORTC), r21  ; (1) Px 2 OUT
    ld   r24, Z+           ; (2) prefetch Block B pat
.if \is_odd
    swap r24               ; (1)
.else
    nop                    ; (1)
.endif

    /* Block A: Pixel 3 (OUT @ +24) */
    lsl  r20               ; (1)
    sbc  r21, r21          ; (1)
    and  r21, r16          ; (1)
    eor  r21, r17          ; (1)
    out  _SFR_IO_ADDR(PORTC), r21  ; (1) Px 3 OUT
    st   Y+, r18           ; (2) store SPI byte into next row buffer
    out  _SFR_IO_ADDR(SPDR), r19   ; (1) kick next SPI read (40 cyc before next `in SPDR`)

    /* Block B: Pixel 4 (OUT @ +32) */
    lsl  r24               ; (1)
    sbc  r21, r21          ; (1)
    and  r21, r22          ; (1)
    eor  r21, r23          ; (1)
    out  _SFR_IO_ADDR(PORTC), r21  ; (1) Px 4 OUT
    ld   r16, X+           ; (2) prefetch next Block A fg
    nop                    ; (1)

    /* Block B: Pixel 5 (OUT @ +40) */
    lsl  r24               ; (1)
    sbc  r21, r21          ; (1)
    and  r21, r22          ; (1)
    eor  r21, r23          ; (1)
    out  _SFR_IO_ADDR(PORTC), r21  ; (1) Px 5 OUT
    ld   r17, X+           ; (2) prefetch next Block A bg
    eor  r16, r17          ; (1) next Block A diff = fg ^ bg

    /* Block B: Pixel 6 (OUT @ +48) */
    lsl  r24               ; (1)
    sbc  r21, r21          ; (1)
    and  r21, r22          ; (1)
    eor  r21, r23          ; (1)
    out  _SFR_IO_ADDR(PORTC), r21  ; (1) Px 6 OUT
    ld   r20, Z+           ; (2) prefetch next Block A pat
.if \is_odd
    swap r20               ; (1)
.else
    nop                    ; (1)
.endif

    /* Block B: Pixel 7 (OUT @ +56) */
    lsl  r24               ; (1)
    sbc  r21, r21          ; (1)
    and  r21, r22          ; (1)
    eor  r21, r23          ; (1)
    out  _SFR_IO_ADDR(PORTC), r21  ; (1) Px 7 OUT
    dec  r25               ; (1)
    brne 1b                ; (2 taken / 1 fall-through)

    /* ---- Epilogue: Blocks 38 & 39 (pixels 152..159) + 20th SPI byte (no extra kick!) ---- */
    nop                    ; (1) compensate brne fall-through -> exact +64 spacing!

    /* Block 38: Pixel 152 */
    lsl  r20               ; (1)
    sbc  r21, r21          ; (1)
    and  r21, r16          ; (1)
    eor  r21, r17          ; (1)
    out  _SFR_IO_ADDR(PORTC), r21  ; (1)
    ld   r22, X+           ; (2) prefetch Block 39 fg
    in   r18, _SFR_IO_ADDR(SPDR)   ; (1) read 20th SPI byte

    /* Block 38: Pixel 153 */
    lsl  r20               ; (1)
    sbc  r21, r21          ; (1)
    and  r21, r16          ; (1)
    eor  r21, r17          ; (1)
    out  _SFR_IO_ADDR(PORTC), r21  ; (1)
    ld   r23, X+           ; (2) prefetch Block 39 bg
    eor  r22, r23          ; (1) Block 39 diff

    /* Block 38: Pixel 154 */
    lsl  r20               ; (1)
    sbc  r21, r21          ; (1)
    and  r21, r16          ; (1)
    eor  r21, r17          ; (1)
    out  _SFR_IO_ADDR(PORTC), r21  ; (1)
    ld   r24, Z+           ; (2) prefetch Block 39 pat
.if \is_odd
    swap r24               ; (1)
.else
    nop                    ; (1)
.endif

    /* Block 38: Pixel 155 */
    lsl  r20               ; (1)
    sbc  r21, r21          ; (1)
    and  r21, r16          ; (1)
    eor  r21, r17          ; (1)
    out  _SFR_IO_ADDR(PORTC), r21  ; (1)
    st   Y+, r18           ; (2) store 20th SPI byte
    nop                    ; (1) do NOT kick a 21st SPI byte!

    /* Block 39: Pixel 156 */
    lsl  r24               ; (1)
    sbc  r21, r21          ; (1)
    and  r21, r22          ; (1)
    eor  r21, r23          ; (1)
    out  _SFR_IO_ADDR(PORTC), r21  ; (1)
    nop                    ; (1)
    nop                    ; (1)
    nop                    ; (1)

    /* Block 39: Pixel 157 */
    lsl  r24               ; (1)
    sbc  r21, r21          ; (1)
    and  r21, r22          ; (1)
    eor  r21, r23          ; (1)
    out  _SFR_IO_ADDR(PORTC), r21  ; (1)
    nop                    ; (1)
    nop                    ; (1)
    nop                    ; (1)

    /* Block 39: Pixel 158 */
    lsl  r24               ; (1)
    sbc  r21, r21          ; (1)
    and  r21, r22          ; (1)
    eor  r21, r23          ; (1)
    out  _SFR_IO_ADDR(PORTC), r21  ; (1)
    nop                    ; (1)
    nop                    ; (1)
    nop                    ; (1)

    /* Block 39: Pixel 159 */
    lsl  r24               ; (1)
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
    out  _SFR_IO_ADDR(PORTC), r1   ; (1) Blank to black exactly 8 cycles after pixel 159

    pop  r29
    pop  r28
    pop  r17
    pop  r16
    ret
.endm

.global ccc_render_scanline_even
ccc_render_scanline_even:
    CCC_RENDER_160_BODY 0

.global ccc_render_scanline_odd
ccc_render_scanline_odd:
    CCC_RENDER_160_BODY 1

/*
 * ccc_render_osd_bar - Compact zero-SRAM bottom-letterbox 64-pixel SPI RAM buffer gauge!
 *
 * 64 px @ 10 cyc/px = 640 active cycles, 2 scanlines tall (1 px == 2 KiB of 124 KiB ring).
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
