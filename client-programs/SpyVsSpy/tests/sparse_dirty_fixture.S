/* Test entry points derive dirty bits on AVR, load a retained raw row from
 * SPI, then run the existing native patch/encode. No host mask is consumed.
 * Source history/retained-row addresses are fixture inputs, not allocations
 * in the final game or the provisional rollback layout.
 */
#define spy_sparse_patch_row spy_dirty_then_patch
#define spy_sparse_patch_encode spy_dirty_then_encode
#include "sparse_cell_fixture.S"
#undef spy_sparse_patch_row
#undef spy_sparse_patch_encode
#include "../src/sparse_dirty.h"
.section .bss
.global spy_sparse_previous,spy_dirty_retained_pointer
spy_sparse_previous: .skip SPY_DIRTY_PREVIOUS_BYTES
spy_dirty_retained_pointer: .skip 3
.section .text.spy_dirty_then_patch,"ax",@progbits
.global spy_dirty_then_patch
spy_dirty_then_patch:
    SPARSE_ENTER
    mov r2,r18
    mov r3,r22
    mov r4,r20
    call spy_sparse_dirty_row
    tst r24
    brne .Ldirty_fixture_return
    lds r22,spy_dirty_retained_pointer
    lds r23,spy_dirty_retained_pointer+1
    lds r24,spy_dirty_retained_pointer+2
    movw r20,r14
    ldi r18,lo8(SPY_SPARSE_BYTES)
    ldi r19,hi8(SPY_SPARSE_BYTES)
    call SpiRamReadInto
    movw r24,r14
    mov r18,r2
    mov r22,r3
    mov r20,r4
    call spy_sparse_patch_row
.Ldirty_fixture_return:
    SPARSE_LEAVE
.section .text.spy_dirty_then_encode,"ax",@progbits
.global spy_dirty_then_encode
spy_dirty_then_encode:
    SPARSE_ENTER
    call spy_dirty_then_patch
    tst r24
    brne .Ldirty_fixture_encode_return
    movw r24,r14
    call spy_sparse_encode
.Ldirty_fixture_encode_return:
    SPARSE_LEAVE
