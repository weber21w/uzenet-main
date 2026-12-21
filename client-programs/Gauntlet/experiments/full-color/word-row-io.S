/* Read/commit only the foreground packet span touched by opaque groups.
 * Read ABI: context r25:r24, physical row r22, tile column r20,
 * nonzero three-cell footprint r18. Write has no arguments; its three-byte
 * span survives merging/encoding in the gap before FC_WORD_COLORS.
 * The selected 32-column camera window is contiguous across physical X31.
 * Full restoration still cleans both copies before dictionary retirement.
 */
#include "word-layout.h"
#include "word-scratch.h"
#if FC_WORD_PACKETS & 15
#error Packet bytes must start at a16-byte boundary for nibble addressing
#endif
.section .text.FullColorWordRowRead,"ax",@progbits
.global FullColorWordRowRead
.type FullColorWordRowRead,@function
FullColorWordRowRead:
    movw r30,r24
    ld r19,Z
    .rept 3
    lsr r19
    .endr
    clr r26
    sbrc r18,0
    rjmp .Lrow_first
    ldi r26,1
    sbrs r18,1
    ldi r26,2
.Lrow_first:
    ldi r27,3
    sbrc r18,2
    rjmp .Lrow_end
    ldi r27,2
    sbrs r18,1
    ldi r27,1
.Lrow_end:
    sub r27,r26
    add r20,r26
    sub r20,r19
    andi r20,31
    add r20,r19
    ldi r24,189
    mul r22,r24
    movw r30,r0
    ldi r24,3
    mul r20,r24
    add r30,r0
    adc r31,r1
    clr r1
    subi r30,lo8(-FC_WORD_VIEW_BASE)
    sbci r31,hi8(-FC_WORD_VIEW_BASE)
    sts FC_WORD_ROW_SPAN,r30
    sts FC_WORD_ROW_SPAN+1,r31
    movw r22,r30
    mul r26,r24
    movw r20,r0
    clr r1
    subi r20,lo8(-FC_WORD_PACKETS)
    sbci r21,hi8(-FC_WORD_PACKETS)
    mov r18,r27
    lsl r18
    add r18,r27
    /* Reuse the actual pointer/count: byte offset low, byte count high. */
    mov r25,r18
    swap r25
    mov r19,r20
    andi r19,15
    or r25,r19
    sts FC_WORD_ROW_SPAN+2,r25
    clr r19
    clr r24
    jmp SpiRamReadInto
.size FullColorWordRowRead,.-FullColorWordRowRead

.section .text.FullColorWordRowWrite,"ax",@progbits
.global FullColorWordRowWrite
.type FullColorWordRowWrite,@function
FullColorWordRowWrite:
    lds r22,FC_WORD_ROW_SPAN
    lds r23,FC_WORD_ROW_SPAN+1
    lds r18,FC_WORD_ROW_SPAN+2
    mov r20,r18
    andi r20,15
    ori r20,lo8(FC_WORD_PACKETS)
    ldi r21,hi8(FC_WORD_PACKETS)
    swap r18
    andi r18,15
    clr r19
    clr r24
    jmp SpiRamWriteFrom
.size FullColorWordRowWrite,.-FullColorWordRowWrite

/* Bounded world Y modulo200 without a general16-bit division.
 * C ABI y r25:r24 in0..479, uint8 result r24; r25 is call-clobbered.
 * On borrow, adding200 back to the low byte recovers the preceding
 * remainder (which is known to fit in one byte). */
.section .text.FullColorWordPhysicalRow,"ax",@progbits
.global FullColorWordPhysicalRow
.type FullColorWordPhysicalRow,@function
FullColorWordPhysicalRow:
    subi r24,lo8(200)
    sbci r25,hi8(200)
    brcs .Lphysical_row_borrow
    subi r24,lo8(200)
    sbci r25,hi8(200)
    brcs .Lphysical_row_borrow
    ret
.Lphysical_row_borrow:
    subi r24,lo8(-200)
    ret
.size FullColorWordPhysicalRow,.-FullColorWordPhysicalRow
