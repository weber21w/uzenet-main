/* Lossless transport split of one validated raw native sparse row.
 * r25:r24=278-byte workspace; r22=raw bytes68..100. Return r24=status0/1.
 * Output: FG pairs128 bytes at0 (four per cell, zero for BG cells), original
 * FG mask at128, packed BG64 bytes at192 (zero for FG cells). Palette selectors
 * at256..271 remain unchanged. Invalid counts/masks leave the whole workspace
 * unchanged. Preserve r1-r17/Y; clobber X/Z/r18-r25/flags. No SPI/I/O/static RAM.
 * The source shadow128..227 is consumed backwards before BG output192..255
 * overwrites it. This is transport glue, not an original 6502 routine.
 */
#include "sparse_config.h"
.section .text.spy_direct_split,"ax",@progbits
.global spy_direct_split
spy_direct_split:
    cpi r22,68
    brsh .Ldirect_argument_low
    rjmp .Ldirect_bad_argument
.Ldirect_argument_low:
    cpi r22,101
    SPARSE_FAR_HS .Ldirect_bad_argument
    sbrc r22,0
    rjmp .Ldirect_bad_argument
    SPARSE_ENTER
    movw r26,r14
    clr r20
    .rept 4
    ld r24,X+
    mov r19,r24
    lsr r19
    andi r19,0x55
    sub r24,r19
    mov r19,r24
    andi r24,0x33
    lsr r19
    lsr r19
    andi r19,0x33
    add r24,r19
    mov r19,r24
    swap r19
    add r24,r19
    andi r24,15
    add r20,r24
    .endr
    cpi r20,17
    SPARSE_FAR_HS .Ldirect_bad
    lsl r20
    subi r20,lo8(-68)
    cp r20,r22
    SPARSE_FAR_NE .Ldirect_bad
    movw r26,r14
    SPARSE_PTR r30,r31,128
    mov r20,r22
.Ldirect_shadow:
    ld r24,X+
    st Z+,r24
    dec r20
    brne .Ldirect_shadow
    SPARSE_PTR r28,r29,128
    ld r2,Y+
    ld r3,Y+
    ld r4,Y+
    ld r5,Y+
    SPARSE_PTR r28,r29,128
    SPARSE_PTR r26,r27,256
    ldi r21,32
.Ldirect_cell:
    sbrc r5,7
    rjmp .Ldirect_fg
    ld r18,-Z
    ld r19,-Z
    st -X,r18
    st -X,r19
    .rept 4
    st -Y,r1
    .endr
    rjmp .Ldirect_next
.Ldirect_fg:
    .rept 4
    ld r18,-Z
    st -Y,r18
    .endr
    st -X,r1
    st -X,r1
.Ldirect_next:
    lsl r2
    rol r3
    rol r4
    rol r5
    dec r21
    brne .Ldirect_cell
    clr r24
    SPARSE_LEAVE
.Ldirect_bad:
    ldi r24,1
    SPARSE_LEAVE
.Ldirect_bad_argument:
    ldi r24,1
    ret
