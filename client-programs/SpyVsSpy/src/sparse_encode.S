/* Pack one lossless identity line for a future full-source-RAM raster.
 * r25:r24=278-byte workspace; return r24=status, r22=encoded length.
 * Preserve r2-r17/Y/r1=0. No I/O. More than 16 composite cells returns1
 * without changing any workspace byte. Successful packing replaces the pixel
 * prefix; bytes from encoded length through pixel255 remain unchanged.
 */
#include "sparse_config.h"
.section .progmem.spy_sparse_encoding,"a",@progbits
.Lsparse_pairs: .incbin "../data/sparse/pair-encode.bin"
.section .text.spy_sparse_encode,"ax",@progbits
.global spy_sparse_encode
spy_sparse_encode:
    SPARSE_ENTER
    movw r26,r14
    clr r8
    clr r9
    clr r10
    clr r11
    clr r17
    ldi r16,32
.Lsparse_preflight_cell:
    ldi r18,8
    clr r19
.Lsparse_preflight_pixel:
    ld r20,X+
    or r19,r20
    dec r18
    brne .Lsparse_preflight_pixel
    lsr r11
    ror r10
    ror r9
    ror r8
    andi r19,12
    breq .Lsparse_preflight_next
    inc r17
    set
    bld r11,7
.Lsparse_preflight_next:
    dec r16
    brne .Lsparse_preflight_cell
    cpi r17,17
    brlo .Lsparse_encoding_valid
    ldi r24,1
    clr r22
    SPARSE_LEAVE
.Lsparse_encoding_valid:
    /* Defer the mask until all pixels have been consumed. Read all eight
     * pixels of each cell before any output store: the four-byte header
     * would otherwise make the first cell overwrite its unread pixels.
     * After cell0, output advances <=4 while input advances8, so the writer
     * stays behind the reader for every mixture of BG/foreground cells. */
    movw r2,r8
    movw r4,r10
    SPARSE_PTR r28,r29,SPY_SPARSE_ENCODED+4
    movw r26,r14
    ldi r16,32
.Lsparse_pack_cell:
    lsr r11
    ror r10
    ror r9
    ror r8
    brcs .Lsparse_pack_foreground
.Lsparse_pack_background:
    rcall .Lsparse_encode_pair
    mov r12,r24
    rcall .Lsparse_encode_pair
    swap r24
    or r24,r12
    mov r6,r24
    rcall .Lsparse_encode_pair
    mov r12,r24
    rcall .Lsparse_encode_pair
    swap r24
    or r24,r12
    st Y+,r6
    st Y+,r24
    rjmp .Lsparse_pack_next
.Lsparse_pack_foreground:
    rcall .Lsparse_encode_pair
    mov r6,r24
    rcall .Lsparse_encode_pair
    mov r7,r24
    rcall .Lsparse_encode_pair
    mov r12,r24
    rcall .Lsparse_encode_pair
    st Y+,r6
    st Y+,r7
    st Y+,r12
    st Y+,r24
.Lsparse_pack_next:
    dec r16
    brne .Lsparse_pack_cell
    mov r22,r28
    sub r22,r14 /* Y-base modulo256 equals the 68..100-byte length. */
    movw r30,r14
    st Z+,r2
    st Z+,r3
    st Z+,r4
    st Z,r5
    SPARSE_PTR r30,r31,SPY_SPARSE_LENGTH
    st Z,r22
    clr r24
    SPARSE_LEAVE
.Lsparse_encode_pair:
    ld r18,X+
    ld r19,X+
    andi r18,15
    andi r19,15
    swap r19
    or r18,r19
    ldi r30,lo8(.Lsparse_pairs)
    ldi r31,hi8(.Lsparse_pairs)
    add r30,r18
    adc r31,r1
    lpm r24,Z
    ret
