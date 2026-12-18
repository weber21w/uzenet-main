/* Expand one retained sparse packet to 256 raw identity bytes in place.
 * r25:r24=278-byte workspace, r22=packet length68..100. Return r24=0/1 bad
 * packet geometry. Bad input changes no workspace bytes. Preserve r2-r17/Y/r1.
 * Selectors/scratch256..277 survive. Opacity/ownership are composition scratch,
 * not persistent pixels: unchanged cells need only identities for repacking;
 * changed cells are fully recomposed from current original NT/CHR/OAM.
 */
#include "sparse_config.h"
.section .progmem.spy_sparse_decoding,"a",@progbits
.Lsparse_vertices: .incbin "../data/sparse/pair-vertices.bin"
.section .text.spy_sparse_decode,"ax",@progbits
.global spy_sparse_decode
spy_sparse_decode:
    cpi r22,68
    brsh .Ldecode_minimum
    rjmp .Ldecode_bad_argument
.Ldecode_minimum:
    cpi r22,101
    SPARSE_FAR_HS .Ldecode_bad_argument
    sbrc r22,0
    rjmp .Ldecode_bad_argument
    SPARSE_ENTER
    movw r26,r14
    ld r2,X+
    ld r3,X+
    ld r4,X+
    ld r5,X
    movw r8,r2
    movw r10,r4
    clr r17
    ldi r16,32
.Ldecode_count:
    lsr r11
    ror r10
    ror r9
    ror r8
    adc r17,r1
    dec r16
    brne .Ldecode_count
    cpi r17,17
    SPARSE_FAR_HS .Ldecode_bad
    lsl r17
    subi r17,lo8(-68)
    cp r17,r22
    SPARSE_FAR_NE .Ldecode_bad
    movw r26,r14
    add r26,r22
    adc r27,r1
    SPARSE_PTR r28,r29,256
    ldi r16,32
.Ldecode_cell:
    /* Prefetch all codes for a cell before any output. For the leftmost
     * 4bpp cell its encoded bytes overlap its expanded output. */
    sbrc r5,7
    rjmp .Ldecode_foreground
    ld r18,-X
    mov r8,r18
    andi r18,15
    mov r8,r18
    ld r18,X
    swap r18
    andi r18,15
    mov r9,r18
    ld r18,-X
    mov r6,r18
    andi r18,15
    mov r6,r18
    ld r18,X
    swap r18
    andi r18,15
    mov r7,r18
    rjmp .Ldecode_pairs
.Ldecode_foreground:
    ld r9,-X
    ld r8,-X
    ld r7,-X
    ld r6,-X
.Ldecode_pairs:
    mov r18,r9
    rcall .Ldecode_pair
    mov r18,r8
    rcall .Ldecode_pair
    mov r18,r7
    rcall .Ldecode_pair
    mov r18,r6
    rcall .Ldecode_pair
    lsl r2
    rol r3
    rol r4
    rol r5
    dec r16
    brne .Ldecode_cell
    clr r24
    SPARSE_LEAVE
.Ldecode_bad:
    ldi r24,1
    SPARSE_LEAVE
.Ldecode_bad_argument:
    ldi r24,1
    ret
.Ldecode_pair:
    ldi r30,lo8(.Lsparse_vertices)
    ldi r31,hi8(.Lsparse_vertices)
    add r30,r18
    adc r31,r1
    lpm r19,Z+
    lpm r20,Z
    st -Y,r20
    st -Y,r19
    ret
