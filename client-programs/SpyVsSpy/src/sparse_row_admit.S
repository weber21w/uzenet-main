/* Prepare the source's first-eight sprite indices for one scanline.
 * r25:r24=12-byte destination, r18=y, r22=PPUCTRL, r20=PPUMASK.
 * Return r24=status0/2 invalid Y; preserve r2-r17/Y/r1=0. Source OAM lives in
 * caller-owned spy_sparse_oam[256]. No SPI/I/O/source state writes. Admission
 * includes transparent, off-right and left-clipped records, before pixel/X
 * tests, matching sparse_line.S. No field-wide tile limit is imposed.
 */
#include "sparse_config.h"
#include "sparse_admit.h"
.section .text.spy_sparse_row_admit,"ax",@progbits
.global spy_sparse_row_admit
spy_sparse_row_admit:
    cpi r18,240
    brlo .Ladmit_argument
    ldi r24,2
    ret
.Ladmit_argument:
    SPARSE_ENTER
    mov r2,r18
    mov r3,r22
    mov r4,r20
    movw r28,r14
    st Y,r1
    std Y+SPY_ADMIT_Y,r2
    andi r22,32
    std Y+SPY_ADMIT_HEIGHT,r22
    andi r20,16
    std Y+SPY_ADMIT_ENABLED,r20
    adiw r28,SPY_ADMIT_INDICES
    ldi r18,255
    ldi r19,8
.Ladmit_clear_indices:
    st Y+,r18
    dec r19
    brne .Ladmit_clear_indices
    sbrs r4,4
    rjmp .Ladmit_done
    clr r5
    clr r6
    ldi r17,8
    sbrc r3,5
    ldi r17,16
    ldi r26,lo8(spy_sparse_oam)
    ldi r27,hi8(spy_sparse_oam)
    movw r28,r14
    adiw r28,SPY_ADMIT_INDICES
.Ladmit_record:
    ld r18,X
    cp r18,r2
    brsh .Ladmit_next
    mov r19,r2
    sub r19,r18
    dec r19
    cp r19,r17
    brsh .Ladmit_next
    st Y+,r5
    inc r6
    ldi r18,8
    cp r6,r18
    breq .Ladmit_count
.Ladmit_next:
    adiw r26,4
    inc r5
    ldi r18,64
    cp r5,r18
    brlo .Ladmit_record
.Ladmit_count:
    movw r28,r14
    st Y,r6
.Ladmit_done:
    clr r24
    SPARSE_LEAVE
