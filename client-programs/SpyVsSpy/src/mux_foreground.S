/* Native lossless FG-only snapshot from original CHR/NT/OAM. The compositor
 * is the same source-derived sparse_oam_line used by direct_oam_frame.S.
 * r25:r24=278-byte workspace, r22=PPUCTRL, r20=PPUMASK; caller supplies
 * spy_sparse_oam[256]. OAM is copied from canonical SPI source state first.
 * Return r24=0, r23:r22=published extent; status1/zero extent on error.
 * Preserve r2-r17/Y, r1=0. Own SPI, blank scanout and hold inputs stable.
 * Pixels retain original behind-BG ownership, flips and first-eight admission.
 * Header magic is invalidated before work and published only after all rows.
 * Palette emphasis remains identity metadata, not a claim of DAC support.
 * This cold pass is not incremental composition or an active-field deadline.
 */
#include "sparse_config.h"
#include "mux_foreground.h"
.macro MUX_FG_PTR offset
    ldi r22,lo8(SPY_MUX_FG_BASE+\offset)
    ldi r23,hi8(SPY_MUX_FG_BASE+\offset)
    ldi r24,hh8(SPY_MUX_FG_BASE+\offset)
.endm
.section .text.spy_mux_foreground,"ax",@progbits
.global spy_mux_foreground
spy_mux_foreground:
    SPARSE_ENTER
    mov r3,r22
    mov r4,r20
    MUX_FG_PTR SPY_MUX_FG_HEADER
    clr r20
    call SpiRamWriteU8
    ldi r24,hh8(SPY_SPI_STATE+0x200)
    ldi r22,lo8(SPY_SPI_STATE+0x200)
    ldi r23,hi8(SPY_SPI_STATE+0x200)
    ldi r20,lo8(spy_sparse_oam)
    ldi r21,hi8(spy_sparse_oam)
    clr r18
    ldi r19,1
    call SpiRamReadInto
    clr r8
    clr r10
    clr r11
.Lmux_fg_line:
    movw r24,r14
    mov r22,r3
    mov r20,r4
    mov r18,r8
    call spy_sparse_oam_line
    tst r24
    SPARSE_FAR_NE .Lmux_fg_error
    movw r24,r14
    call spy_direct_split
    tst r24
    SPARSE_FAR_NE .Lmux_fg_error
    rcall .Lmux_fg_offset
    MUX_FG_PTR SPY_MUX_FG_MASKS
    mov r18,r8
    clr r19
    lsl r18
    rol r19
    lsl r18
    rol r19
    add r22,r18
    adc r23,r19
    SPARSE_PTR r20,r21,128
    ldi r18,4
    clr r19
    call SpiRamWriteFrom
    /* Compact complete four-byte FG cell rows in their displayed order.
     * Destination never overtakes source; background cells consume no space.
     */
    SPARSE_PTR r30,r31,128
    ld r18,Z+
    ld r19,Z+
    ld r20,Z+
    ld r21,Z
    movw r26,r14
    movw r28,r14
    ldi r16,32
    clr r17
.Lmux_fg_compact:
    lsr r21
    ror r20
    ror r19
    ror r18
    brcc .Lmux_fg_bg_cell
    .rept 4
    ld r24,X+
    st Y+,r24
    .endr
    ldi r24,4
    add r17,r24
    rjmp .Lmux_fg_compact_next
.Lmux_fg_bg_cell:
    adiw r26,4
.Lmux_fg_compact_next:
    dec r16
    brne .Lmux_fg_compact
    movw r12,r10
    add r12,r17
    adc r13,r1
    ldi r18,lo8(SPY_MUX_FG_MAX_PIXELS)
    ldi r19,hi8(SPY_MUX_FG_MAX_PIXELS)
    cp r18,r12
    cpc r19,r13
    brsh .Lmux_fg_capacity_ok
    rjmp .Lmux_fg_error
.Lmux_fg_capacity_ok:
    tst r17
    breq .Lmux_fg_palette
    MUX_FG_PTR SPY_MUX_FG_PIXELS
    add r22,r10
    adc r23,r11
    movw r20,r14
    mov r18,r17
    clr r19
    call SpiRamWriteFrom
.Lmux_fg_palette:
    movw r10,r12
    mov r18,r8
    andi r18,15
    brne .Lmux_fg_next
    SPARSE_PTR r26,r27,SPY_SPARSE_PALETTE_ROW
    movw r30,r14
    ldi r16,4
.Lmux_fg_pack_palettes:
    ld r20,X+
    ld r18,X+
    lsl r18
    lsl r18
    or r20,r18
    ld r18,X+
    swap r18
    or r20,r18
    ld r18,X+
    swap r18
    lsl r18
    lsl r18
    or r20,r18
    st Z+,r20
    dec r16
    brne .Lmux_fg_pack_palettes
    MUX_FG_PTR SPY_MUX_FG_PALETTES
    mov r18,r8
    lsr r18
    lsr r18
    add r22,r18
    adc r23,r1
    movw r20,r14
    ldi r18,4
    clr r19
    call SpiRamWriteFrom
.Lmux_fg_next:
    inc r8
    ldi r18,240
    cp r8,r18
    SPARSE_FAR_NE .Lmux_fg_line
    rcall .Lmux_fg_offset
    movw r26,r14
    ldi r18,64
.Lmux_fg_clear_header:
    st X+,r1
    dec r18
    brne .Lmux_fg_clear_header
    movw r28,r14
    ldi r18,1
    std Y+4,r18
    std Y+5,r3
    std Y+6,r4
    ldi r18,240
    std Y+8,r18
    std Y+10,r10
    std Y+11,r11
    ldi r18,lo8(SPY_MUX_FG_PIXELS)
    std Y+12,r18
    ldi r18,hi8(SPY_MUX_FG_PIXELS)
    std Y+13,r18
    ldi r24,hh8(SPY_PPU_PALETTE)
    ldi r22,lo8(SPY_PPU_PALETTE)
    ldi r23,hi8(SPY_PPU_PALETTE)
    SPARSE_PTR r20,r21,16
    ldi r18,32
    clr r19
    call SpiRamReadInto
    MUX_FG_PTR SPY_MUX_FG_HEADER
    movw r20,r14
    ldi r18,64
    clr r19
    call SpiRamWriteFrom
.global spy_mux_foreground_publish
spy_mux_foreground_publish:
    ldi r18,'M'
    st Y,r18
    ldi r18,'F'
    std Y+1,r18
    ldi r18,'G'
    std Y+2,r18
    ldi r18,'S'
    std Y+3,r18
    MUX_FG_PTR SPY_MUX_FG_HEADER
    movw r20,r14
    ldi r18,4
    clr r19
    call SpiRamWriteFrom
    movw r22,r10
    subi r22,lo8(-(SPY_MUX_FG_PIXELS))
    sbci r23,hi8(-(SPY_MUX_FG_PIXELS))
    clr r24
    SPARSE_LEAVE
.Lmux_fg_error:
    ldi r24,1
    clr r22
    clr r23
    SPARSE_LEAVE
.Lmux_fg_offset:
    MUX_FG_PTR SPY_MUX_FG_OFFSETS
    mov r18,r8
    clr r19
    lsl r18
    rol r19
    add r22,r18
    adc r23,r19
    movw r20,r10
    call SpiRamWriteU16
    ret
