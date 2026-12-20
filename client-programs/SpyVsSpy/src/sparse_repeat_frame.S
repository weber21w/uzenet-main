/* Native lossless repeat-field producer, caller-owned unpublished buffer.
 * Version2 stores [packet-byte-count, packet] for each of 240 rows. Packets
 * are either original raw data or spy_sparse_repeat's lossless encoding.
 * The length prefix is not included in its own byte count. All rows retain
 * original foreground masks, pair indexes and BG palette identities.
 * r25:r24=278-byte line workspace; r22=buffer0/1, r20=PPUCTRL, r18=PPUMASK.
 * Return r24=0 and r23:r22=frame bytes; status1=composition/capacity error,
 * status2=invalid buffer (no effects). Preserve r2-r17/Y/r1=0.
 * Caller owns SPI and keeps source NT/palette/OAM stable for this operation.
 * Invalidates old magic first; writes new magic last, then caller may publish.
 * This implements data construction, not raster, incremental work or cadence.
 */
#include "sparse_config.h"
#include "sparse_repeat_frame.h"
#include "ppu_config.h"
.macro FRAME_PTR offset
    movw r22,r6
    subi r22,lo8(-(\offset))
    sbci r23,hi8(-(\offset))
    ldi r24,1
.endm
.section .text.spy_sparse_repeat_frame,"ax",@progbits
.global spy_sparse_repeat_frame
spy_sparse_repeat_frame:
    cpi r22,2
    brlo .Lrepeat_frame_valid
    ldi r24,2
    clr r22
    clr r23
    ret
.Lrepeat_frame_valid:
    SPARSE_ENTER
    mov r3,r20
    mov r4,r18
    ldi r18,lo8(SPY_REPEAT_FRAME0)
    mov r6,r18
    ldi r18,hi8(SPY_REPEAT_FRAME0)
    mov r7,r18
    tst r22
    breq .Lrepeat_frame_base
    ldi r18,lo8(SPY_REPEAT_FRAME1)
    mov r6,r18
    ldi r18,hi8(SPY_REPEAT_FRAME1)
    mov r7,r18
.Lrepeat_frame_base:
    FRAME_PTR 0
    clr r20
    call SpiRamWriteU8
    clr r8
    clr r10
    clr r11
.Lrepeat_frame_line:
    movw r24,r14
    mov r22,r3
    mov r20,r4
    mov r18,r8
    call spy_sparse_line
    tst r24
    SPARSE_FAR_NE .Lrepeat_frame_error
    movw r24,r14
    call spy_sparse_repeat
    tst r24
    SPARSE_FAR_NE .Lrepeat_frame_error
    mov r9,r22
    movw r12,r10
    add r12,r9
    adc r13,r1
    ldi r18,1
    add r12,r18
    adc r13,r1
    ldi r18,lo8(SPY_REPEAT_MAX_PIXEL_BYTES)
    ldi r19,hi8(SPY_REPEAT_MAX_PIXEL_BYTES)
    cp r18,r12
    cpc r19,r13
    brsh .Lrepeat_frame_fits
    rjmp .Lrepeat_frame_error
.Lrepeat_frame_fits:
    rcall .Lrepeat_frame_offset
    FRAME_PTR SPY_REPEAT_FRAME_PIXELS
    add r22,r10
    adc r23,r11
    /* Prefix is a count of the following packet, not the total row span. */
    mov r20,r9
    call SpiRamWriteU8
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    SPARSE_PTR r20,r21,SPY_SPARSE_ENCODED
    mov r18,r9
    clr r19
    call SpiRamWriteFrom
    movw r10,r12
    mov r18,r8
    andi r18,15
    brne .Lrepeat_frame_next
    /* One packed palette-map row for each 16 source scanlines. */
    SPARSE_PTR r26,r27,SPY_SPARSE_PALETTE_ROW
    SPARSE_PTR r30,r31,SPY_SPARSE_ENCODED
    ldi r16,4
.Lrepeat_frame_pack_palettes:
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
    brne .Lrepeat_frame_pack_palettes
    FRAME_PTR SPY_REPEAT_FRAME_PALETTES
    mov r18,r8
    lsr r18
    lsr r18
    add r22,r18
    adc r23,r1
    SPARSE_PTR r20,r21,SPY_SPARSE_ENCODED
    ldi r18,4
    clr r19
    call SpiRamWriteFrom
.Lrepeat_frame_next:
    inc r8
    ldi r18,240
    cp r8,r18
    SPARSE_FAR_NE .Lrepeat_frame_line
    rcall .Lrepeat_frame_offset /* final offset[240] */
    movw r26,r14
    ldi r18,64
.Lrepeat_frame_clear_header:
    st X+,r1
    dec r18
    brne .Lrepeat_frame_clear_header
    movw r28,r14
    ldi r18,2
    std Y+4,r18
    std Y+5,r3
    std Y+6,r4
    ldi r18,240
    std Y+8,r18
    std Y+10,r10
    std Y+11,r11
    ldi r18,SPY_REPEAT_FRAME_OFFSETS
    std Y+12,r18
    ldi r18,lo8(SPY_REPEAT_FRAME_PIXELS)
    std Y+14,r18
    ldi r18,hi8(SPY_REPEAT_FRAME_PIXELS)
    std Y+15,r18
    ldi r24,hh8(SPY_PPU_PALETTE)
    ldi r22,lo8(SPY_PPU_PALETTE)
    ldi r23,hi8(SPY_PPU_PALETTE)
    SPARSE_PTR r20,r21,16
    ldi r18,32
    clr r19
    call SpiRamReadInto
    FRAME_PTR 0
    movw r20,r14
    ldi r18,64
    clr r19
    call SpiRamWriteFrom
.global spy_sparse_repeat_frame_publish
spy_sparse_repeat_frame_publish:
    ldi r18,'S'
    st Y,r18
    ldi r18,'P'
    std Y+1,r18
    ldi r18,'R'
    std Y+2,r18
    ldi r18,'S'
    std Y+3,r18
    FRAME_PTR 0
    movw r20,r14
    ldi r18,4
    clr r19
    call SpiRamWriteFrom
    movw r22,r10
    subi r22,lo8(-(SPY_REPEAT_FRAME_PIXELS))
    sbci r23,hi8(-(SPY_REPEAT_FRAME_PIXELS))
    clr r24
    SPARSE_LEAVE
.Lrepeat_frame_error:
    ldi r24,1
    clr r22
    clr r23
    SPARSE_LEAVE
/* Write relative payload offset for current source Y. */
.Lrepeat_frame_offset:
    FRAME_PTR SPY_REPEAT_FRAME_OFFSETS
    mov r18,r8
    clr r19
    lsl r18
    rol r19
    add r22,r18
    adc r23,r19
    movw r20,r10
    call SpiRamWriteU16
    ret
