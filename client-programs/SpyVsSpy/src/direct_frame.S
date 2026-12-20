/* Native field preparation from live original source RAM/NT/CHR/OAM.
 * r25:r24=278-byte workspace, r22=PPUCTRL, r20=PPUMASK.
 * Return r24=0, r23:r22=complete field extent; status1=composition/capacity
 * error, zero extent. Preserve r2-r17/Y, r1=0. Caller owns SPI and holds
 * source inputs stable. No executable loading or source-state mutation.
 * The BG plane feeds direct scanout. Original FG cells, masks, row offsets,
 * palettes and control survive losslessly for a future resident cache.
 * Header is invalidated first, magic published last. No raster deadline or
 * full-field foreground scanout is implemented by this preparation routine.
 */
#include "sparse_config.h"
#include "direct_frame.h"
#include "ppu_config.h"
.macro DIRECT_PTR offset
    ldi r22,lo8(SPY_DIRECT_FRAME_BASE+\offset)
    ldi r23,hi8(SPY_DIRECT_FRAME_BASE+\offset)
    ldi r24,hh8(SPY_DIRECT_FRAME_BASE+\offset)
.endm
.section .text.spy_direct_frame,"ax",@progbits
.global spy_direct_frame
spy_direct_frame:
    SPARSE_ENTER
    mov r3,r22
    mov r4,r20
    DIRECT_PTR SPY_DIRECT_HEADER
    clr r20
    call SpiRamWriteU8
    ldi r18,lo8(SPY_DIRECT_FRAME_BASE)
    mov r6,r18
    ldi r18,hi8(SPY_DIRECT_FRAME_BASE)
    mov r7,r18
    clr r8
    clr r10
    clr r11
.Ldirect_frame_line:
    movw r24,r14
    mov r22,r3
    mov r20,r4
    mov r18,r8
    call spy_sparse_line
    tst r24
    SPARSE_FAR_NE .Ldirect_frame_error
    movw r24,r14
    call spy_direct_split
    tst r24
    SPARSE_FAR_NE .Ldirect_frame_error
    /* Fixed BG row: unused underlying pixels in FG cells are zero. */
    movw r22,r6
    ldi r24,hh8(SPY_DIRECT_FRAME_BASE)
    SPARSE_PTR r20,r21,192
    ldi r18,64
    clr r19
    call SpiRamWriteFrom
    rcall .Ldirect_frame_offset
    DIRECT_PTR SPY_DIRECT_MASKS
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
    /* Compact only selected FG cells. Writer never overtakes the reader. */
    SPARSE_PTR r30,r31,128
    ld r18,Z+
    ld r19,Z+
    ld r20,Z+
    ld r21,Z
    movw r26,r14
    movw r28,r14
    ldi r16,32
    clr r17
.Ldirect_frame_compact:
    lsr r21
    ror r20
    ror r19
    ror r18
    brcc .Ldirect_frame_bg_cell
    .rept 4
    ld r24,X+
    st Y+,r24
    .endr
    ldi r24,4
    add r17,r24
    rjmp .Ldirect_frame_compact_next
.Ldirect_frame_bg_cell:
    adiw r26,4
.Ldirect_frame_compact_next:
    dec r16
    brne .Ldirect_frame_compact
    movw r12,r10
    add r12,r17
    adc r13,r1
    ldi r18,lo8(SPY_DIRECT_MAX_FG_BYTES)
    ldi r19,hi8(SPY_DIRECT_MAX_FG_BYTES)
    cp r18,r12
    cpc r19,r13
    brsh .Ldirect_frame_capacity_ok
    rjmp .Ldirect_frame_error
.Ldirect_frame_capacity_ok:
    tst r17
    breq .Ldirect_frame_palette
    DIRECT_PTR SPY_DIRECT_FOREGROUND
    add r22,r10
    adc r23,r11
    movw r20,r14
    mov r18,r17
    clr r19
    call SpiRamWriteFrom
.Ldirect_frame_palette:
    movw r10,r12
    mov r18,r8
    andi r18,15
    brne .Ldirect_frame_next
    SPARSE_PTR r26,r27,SPY_SPARSE_PALETTE_ROW
    movw r30,r14
    ldi r16,4
.Ldirect_frame_pack_palettes:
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
    brne .Ldirect_frame_pack_palettes
    DIRECT_PTR SPY_DIRECT_PALETTES
    mov r18,r8
    lsr r18
    lsr r18
    add r22,r18
    adc r23,r1
    movw r20,r14
    ldi r18,4
    clr r19
    call SpiRamWriteFrom
.Ldirect_frame_next:
    ldi r18,64
    add r6,r18
    adc r7,r1
    inc r8
    ldi r18,240
    cp r8,r18
    SPARSE_FAR_NE .Ldirect_frame_line
    rcall .Ldirect_frame_offset
    movw r26,r14
    ldi r18,64
.Ldirect_frame_clear_header:
    st X+,r1
    dec r18
    brne .Ldirect_frame_clear_header
    movw r28,r14
    ldi r18,1
    std Y+4,r18
    std Y+5,r3
    std Y+6,r4
    ldi r18,240
    std Y+8,r18
    std Y+10,r10
    std Y+11,r11
    ldi r18,lo8(SPY_DIRECT_FOREGROUND)
    std Y+12,r18
    ldi r18,hi8(SPY_DIRECT_FOREGROUND)
    std Y+13,r18
    ldi r24,hh8(SPY_PPU_PALETTE)
    ldi r22,lo8(SPY_PPU_PALETTE)
    ldi r23,hi8(SPY_PPU_PALETTE)
    SPARSE_PTR r20,r21,16
    ldi r18,32
    clr r19
    call SpiRamReadInto
    DIRECT_PTR SPY_DIRECT_HEADER
    movw r20,r14
    ldi r18,64
    clr r19
    call SpiRamWriteFrom
.global spy_direct_frame_publish
spy_direct_frame_publish:
    ldi r18,'S'
    st Y,r18
    ldi r18,'D'
    std Y+1,r18
    ldi r18,'I'
    std Y+2,r18
    ldi r18,'R'
    std Y+3,r18
    DIRECT_PTR SPY_DIRECT_HEADER
    movw r20,r14
    ldi r18,4
    clr r19
    call SpiRamWriteFrom
    movw r22,r10
    subi r22,lo8(-(SPY_DIRECT_FOREGROUND))
    sbci r23,hi8(-(SPY_DIRECT_FOREGROUND))
    clr r24
    SPARSE_LEAVE
.Ldirect_frame_error:
    ldi r24,1
    clr r22
    clr r23
    SPARSE_LEAVE
.Ldirect_frame_offset:
    DIRECT_PTR SPY_DIRECT_OFFSETS
    mov r18,r8
    clr r19
    lsl r18
    rol r19
    add r22,r18
    adc r23,r19
    movw r20,r10
    call SpiRamWriteU16
    ret
