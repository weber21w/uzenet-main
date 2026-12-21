/* Test the two horizontal cells of a floor actor. C ABI x r24,y r22;
 * result r24 is nonzero if either cell already contains foreground.
 * A shared bitmap byte needs one read. Column31 wraps within the same row.
 * Raw ReadU8 preserves r18:r23, so no saved-register frame is necessary.
 */
#include "word-layout.h"
.section .text.FullColorWordOccupiedPair,"ax",@progbits
.global FullColorWordOccupiedPair
.type FullColorWordOccupiedPair,@function
FullColorWordOccupiedPair:
    mov r18,r24
    andi r18,7
    lsr r24
    lsr r24
    lsr r24
    andi r24,3
    mov r19,r24
1:  cpi r22,25
    brlo 2f
    subi r22,25
    rjmp 1b
2:  clr r23
    lsl r22
    lsl r22
    add r22,r19
    adc r23,r1
    subi r22,lo8(-FC_WORD_DIRTY_BASE)
    sbci r23,hi8(-FC_WORD_DIRTY_BASE)
    clr r24
    call SpiRamReadU8
    cpi r18,7
    breq .Loccupied_edge
    ldi r20,3
    tst r18
    breq 4f
3:  lsl r20
    dec r18
    brne 3b
4:  and r24,r20
    ret
.Loccupied_edge:
    andi r24,128
    brne 5f
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    cpi r19,3
    brne 6f
    subi r22,4
    sbci r23,0
6:  call SpiRamReadU8
    andi r24,1
5:  ret
.size FullColorWordOccupiedPair,.-FullColorWordOccupiedPair

/* Three horizontal cells for unaligned hero-cache eligibility. Shift a
 * 16-bit mask before reading, then fetch a second byte only if required.
 * C ABI x r24,y r22; nonzero result means occupied. ReadU8 preserves
 * r18:r23. Physical columns wrap31/0 and rows wrap24/0, as for the pair. */
.section .text.FullColorWordOccupiedTriple,"ax",@progbits
.global FullColorWordOccupiedTriple
.type FullColorWordOccupiedTriple,@function
FullColorWordOccupiedTriple:
    mov r18,r24
    andi r18,7
    lsr r24
    lsr r24
    lsr r24
    andi r24,3
    mov r19,r24
1:  cpi r22,25
    brlo 2f
    subi r22,25
    rjmp 1b
2:  clr r23
    lsl r22
    lsl r22
    add r22,r19
    adc r23,r1
    subi r22,lo8(-FC_WORD_DIRTY_BASE)
    sbci r23,hi8(-FC_WORD_DIRTY_BASE)
    ldi r20,7
    clr r21
    tst r18
    breq 4f
3:  lsl r20
    rol r21
    dec r18
    brne 3b
4:  clr r24
    call SpiRamReadU8
    and r24,r20
    brne 5f
    tst r21
    breq 5f
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    cpi r19,3
    brne 6f
    subi r22,4
    sbci r23,0
6:  call SpiRamReadU8
    and r24,r21
5:  ret
.size FullColorWordOccupiedTriple,.-FullColorWordOccupiedTriple
