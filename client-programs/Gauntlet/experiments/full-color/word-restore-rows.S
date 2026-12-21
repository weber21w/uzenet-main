/* Restore 1..4 adjacent clean tiles staged at 0x500 (24 bytes each).
 * C ABI: physical tile column r24, tile row r22, width r20,
 * selected camera coarse X+1 r18 (zero restores both copies).
 * Transpose templates into row bursts, then write the selected copy or both
 * copies (clipping the mirror at column31). Selected spans must not cross
 * the camera's physical column cut. No new SRAM.
 */
#include "word-layout.h"
#include "word-scratch.h"
.section .text.FullColorWordRestoreRows,"ax",@progbits
.global FullColorWordRestoreRows
.type FullColorWordRestoreRows,@function
FullColorWordRestoreRows:
    .irp n,12,13,14,15,16,17,28,29
    push r\n
    .endr
    mov r16,r20
    tst r18
    breq .Lrestore_both
    dec r18
    andi r18,31
    cp r24,r18
    brsh 2f
    subi r24,-32
2:  clr r13
    rjmp .Lrestore_column_ready
.Lrestore_both:
    ldi r18,31
    sub r18,r24
    cp r18,r20
    brlo 1f
    mov r18,r20
1:  ldi r19,3
    mul r18,r19
    mov r13,r0
.Lrestore_column_ready:
    ldi r18,3
    mul r20,r18
    mov r12,r0
    ldi r18,3
    mul r24,r18
    movw r14,r0
    ldi r18,lo8(1512)
    mul r22,r18
    add r14,r0
    adc r15,r1
    ldi r18,hi8(1512)
    mul r22,r18
    add r15,r0
    clr r1
    ldi r18,hi8(FC_WORD_VIEW_BASE)
    add r15,r18
    ldi r28,lo8(FC_WORD_SOURCE)
    ldi r29,hi8(FC_WORD_SOURCE)
    ldi r17,8
.Lrestore_row:
    movw r26,r28
    ldi r30,lo8(FC_WORD_RESTORE_LINE)
    ldi r31,hi8(FC_WORD_RESTORE_LINE)
    .rept 3
    ld r19,X+
    st Z+,r19
    .endr
    cpi r16,1
    breq .Lrestore_gathered
    /* Repeated tile IDs reference the first staged template directly.
     * Offset0 is always zero; the other three offsets are <=72. */
.macro restore_gather slot
    lds r19,FC_WORD_RESTORE_OFFSETS+\slot
    movw r26,r28
    add r26,r19
    adc r27,r1
    .rept 3
    ld r19,X+
    st Z+,r19
    .endr
.endm
    restore_gather 1
    cpi r16,2
    breq .Lrestore_gathered
    restore_gather 2
    cpi r16,3
    breq .Lrestore_gathered
    restore_gather 3
.Lrestore_gathered:
    movw r22,r14
    mov r18,r12
    rcall .Lrestore_write
    tst r13
    breq .Lrestore_next
    movw r22,r14
    subi r22,lo8(-96)
    sbci r23,hi8(-96)
    mov r18,r13
    rcall .Lrestore_write
.Lrestore_next:
    adiw r28,3
    ldi r18,189
    add r14,r18
    adc r15,r1
    dec r17
    brne .Lrestore_row
    .irp n,29,28,17,16,15,14,13,12
    pop r\n
    .endr
    ret
.Lrestore_write:
    ldi r20,lo8(FC_WORD_RESTORE_LINE)
    ldi r21,hi8(FC_WORD_RESTORE_LINE)
    clr r19
    clr r24
    jmp SpiRamWriteFrom
.size FullColorWordRestoreRows,.-FullColorWordRestoreRows
