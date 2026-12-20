/* Update selected cells of a retained source-identity row, native AVR.
 * r25:r24=278-byte workspace containing previous raw pixels and selectors,
 * r22=PPUCTRL, r20=PPUMASK, r18=y0..239; spy_sparse_dirty_mask[4] selects cells.
 * Caller supplies stable spy_sparse_oam[256] and spy_sparse_admit[12], owns SPI
 * and keeps scanout blank. It must mark every affected cell, including changes
 * to sprite admission, BG tiles/clipping and background palette selectors.
 * Raw: r24=status0/2, r22=cells updated. Zero mask is a true retained-row no-op.
 * Encode: same inputs, then existing sparse encoding; r22=packet length68..100.
 * Both preserve r2-r17/Y/r1=0. Invalid arguments leave the workspace unchanged;
 * an unexpected child error retains preceding cell effects. Neither publishes
 * a raster field or supplies dirty tracking/gameplay scheduling on its own.
 */
#include "sparse_config.h"
.section .text.spy_sparse_patch_row,"ax",@progbits
.global spy_sparse_patch_row
spy_sparse_patch_row:
    cpi r18,240
    brlo .Lpatch_argument
    ldi r24,2
    clr r22
    ret
.Lpatch_argument:
    SPARSE_ENTER
    mov r2,r18
    mov r3,r22
    mov r4,r20
    lds r6,spy_sparse_dirty_mask
    lds r7,spy_sparse_dirty_mask+1
    lds r8,spy_sparse_dirty_mask+2
    lds r9,spy_sparse_dirty_mask+3
    clr r16
    mov r18,r6
    or r18,r7
    or r18,r8
    or r18,r9
    breq .Lpatch_done
    ldi r24,lo8(spy_sparse_admit)
    ldi r25,hi8(spy_sparse_admit)
    mov r18,r2
    mov r22,r3
    mov r20,r4
    call spy_sparse_row_admit
    tst r24
    brne .Lpatch_return
    clr r5
.Lpatch_cell:
    lsr r9
    ror r8
    ror r7
    ror r6
    brcc .Lpatch_next
    movw r24,r14
    mov r22,r3
    mov r20,r4
    mov r18,r2
    mov r21,r5
    call spy_sparse_oam_cell_cached
    tst r24
    brne .Lpatch_return
    inc r16
.Lpatch_next:
    inc r5
    mov r18,r6
    or r18,r7
    or r18,r8
    or r18,r9
    brne .Lpatch_cell
.Lpatch_done:
    mov r22,r16
    clr r24
.Lpatch_return:
    SPARSE_LEAVE
.section .text.spy_sparse_patch_encode,"ax",@progbits
.global spy_sparse_patch_encode
spy_sparse_patch_encode:
    SPARSE_ENTER
    call spy_sparse_patch_row
    tst r24
    brne .Lpatch_encode_return
    movw r24,r14
    call spy_sparse_encode
.Lpatch_encode_return:
    SPARSE_LEAVE
