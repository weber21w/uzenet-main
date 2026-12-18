#define spy_mux_foreground spy_sparse_dirty_field
#define spy_mux_background_row spy_dirty_row_batch
#include "mux_foreground_fixture.S"
#include "../src/sparse_dirty_field.h"
.section .bss
.global spy_sparse_previous,spy_sparse_dirty_target,spy_sparse_dirty_mask
spy_sparse_previous: .skip SPY_DIRTY_PREVIOUS_BYTES
spy_sparse_dirty_target: .skip 3
spy_sparse_dirty_mask: .skip 4
.section .text.spy_dirty_row_batch,"ax",@progbits
.global spy_dirty_row_batch
spy_dirty_row_batch:
    SPARSE_ENTER
    mov r3,r22
    mov r4,r20
    clr r2
.Ldirty_row_batch:
    movw r24,r14
    mov r18,r2
    mov r22,r3
    mov r20,r4
    call spy_sparse_dirty_row
    tst r24
    brne .Ldirty_row_batch_done
    mov r22,r2
    clr r23
    lsl r22
    rol r23
    lsl r22
    rol r23
    lds r18,spy_sparse_dirty_target
    lds r19,spy_sparse_dirty_target+1
    lds r24,spy_sparse_dirty_target+2
    add r22,r18
    adc r23,r19
    adc r24,r1
    ldi r20,lo8(spy_sparse_dirty_mask)
    ldi r21,hi8(spy_sparse_dirty_mask)
    ldi r18,4
    clr r19
    call SpiRamWriteFrom
    inc r2
    ldi r18,240
    cp r2,r18
    brlo .Ldirty_row_batch
    clr r24
.Ldirty_row_batch_done:
    SPARSE_LEAVE
