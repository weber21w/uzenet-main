/* Select up to four adjacent set cells without shifting a 32-bit C value.
 * ABI: physical row r24, starting column r22; uint16 result r25:r24 is
 * width:start (zero when finished). The bitmap is not modified by scanning.
 */
#include "word-layout.h"
#include "word-scratch.h"
#if (FC_WORD_RESTORE_BITS & 255)+100 > 256
#error Restore bitmap must fit within one SRAM page
#endif
.section .text.FullColorWordRestoreSpan,"ax",@progbits
.global FullColorWordRestoreSpan
.type FullColorWordRestoreSpan,@function
FullColorWordRestoreSpan:
    cpi r24,25
    brsh .Lrestore_span_none
    cpi r22,32
    brsh .Lrestore_span_none
    mov r18,r22
    lsl r24
    lsl r24
    mov r20,r22
    .rept 3
    lsr r20
    .endr
    add r24,r20
    mov r30,r24
    subi r30,lo8(-FC_WORD_RESTORE_BITS)
    ldi r31,hi8(FC_WORD_RESTORE_BITS)
    ld r20,Z+
    mov r19,r18
    andi r19,7
    breq .Lrestore_span_byte
1:  lsr r20
    dec r19
    brne 1b
.Lrestore_span_byte:
    tst r20
    brne .Lrestore_span_bit
    ori r18,7
    inc r18
    cpi r18,32
    brsh .Lrestore_span_none
    ld r20,Z+
    rjmp .Lrestore_span_byte
.Lrestore_span_bit:
    sbrc r20,0
    rjmp .Lrestore_span_found
    lsr r20
    inc r18
    rjmp .Lrestore_span_bit
.Lrestore_span_found:
    mov r24,r18
    mov r19,r20
    andi r19,15
    cpi r19,15
    brne .Lrestore_span_short
    ldi r25,4
    ret
.Lrestore_span_short:
    clr r25
.Lrestore_span_width:
    inc r25
    inc r18
    lsr r20
    cpi r25,4
    breq .Lrestore_span_done
    cpi r18,32
    breq .Lrestore_span_done
    mov r19,r18
    andi r19,7
    brne 2f
    ld r20,Z+
2:  sbrc r20,0
    rjmp .Lrestore_span_width
.Lrestore_span_done:
    ret
.Lrestore_span_none:
    clr r24
    clr r25
    ret
.size FullColorWordRestoreSpan,.-FullColorWordRestoreSpan

/* Intersect one patch row with existing foreground ownership. Raw bulk
 * reads preserve their address arguments, so the row offset survives the
 * SPI call without a saved register frame. Return the OR of filtered bytes.
 */
.section .text.FullColorWordRestoreIntersect,"ax",@progbits
.global FullColorWordRestoreIntersect
.type FullColorWordRestoreIntersect,@function
FullColorWordRestoreIntersect:
    mov r22,r24
    lsl r22
    lsl r22
    clr r23
    subi r22,lo8(-FC_WORD_DIRTY_BASE)
    sbci r23,hi8(-FC_WORD_DIRTY_BASE)
    ldi r20,lo8(FC_WORD_SOURCE)
    ldi r21,hi8(FC_WORD_SOURCE)
    ldi r18,4
    clr r19
    clr r24
    call SpiRamReadInto
    mov r30,r22
    subi r30,lo8(FC_WORD_DIRTY_BASE)
    subi r30,lo8(-FC_WORD_RESTORE_BITS)
    ldi r31,hi8(FC_WORD_RESTORE_BITS)
    movw r26,r20
    clr r25
    .rept 4
    ld r20,X+
    ld r18,Z
    and r20,r18
    st Z+,r20
    or r25,r20
    .endr
    mov r24,r25
    ret
.size FullColorWordRestoreIntersect,.-FullColorWordRestoreIntersect

/* Intersect and release just this ownership row. Only intersected cells are
 * removed; cells outside the patch retain their previous ownership. The
 * original helper remains available to component callers without mutation.
 * Release precedes template staging, which borrows FC_WORD_SOURCE. */
.section .text.FullColorWordRestoreIntersectRelease,"ax",@progbits
.global FullColorWordRestoreIntersectRelease
.type FullColorWordRestoreIntersectRelease,@function
FullColorWordRestoreIntersectRelease:
    call FullColorWordRestoreIntersect
    tst r24
    breq .Lrestore_release_done
    /* Intersect preserves r23:r22 = dirty row address and leaves Z just
     * beyond its four filtered patch bytes. X ended after the original row. */
    sbiw r30,4
    ldi r26,lo8(FC_WORD_SOURCE)
    ldi r27,hi8(FC_WORD_SOURCE)
    .rept 4
    ld r18,Z+
    com r18
    ld r19,X
    and r19,r18
    st X+,r19
    .endr
    ldi r20,lo8(FC_WORD_SOURCE)
    ldi r21,hi8(FC_WORD_SOURCE)
    ldi r18,4
    clr r19
    clr r24
    call SpiRamWriteFrom
    ldi r24,1
.Lrestore_release_done:
    ret
.size FullColorWordRestoreIntersectRelease,.-FullColorWordRestoreIntersectRelease
