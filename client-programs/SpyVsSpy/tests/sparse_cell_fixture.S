/* Reuse the cold phase allocation. Mode0 captures120 rows from mux_prepare_y;
 * mode1 selects method0 cached,1 uncached,2 whole-row baseline,3 admission,
 * 4 retained-row patch,5 retained-row patch and encode.
 */
#define spy_mux_foreground spy_cell_batch
#define spy_mux_background_row spy_cell_one
#include "mux_foreground_fixture.S"
#include "../src/sparse_admit.h"
.section .bss
.global spy_sparse_admit,cell_column,cell_method,spy_sparse_dirty_mask
spy_sparse_admit: .skip SPY_ADMIT_BYTES
cell_column: .skip 1
cell_method: .skip 1
spy_sparse_dirty_mask: .skip 4
.section .text.spy_cell_one,"ax",@progbits
.global spy_cell_one
spy_cell_one:
    lds r19,cell_method
    cpi r19,4
    breq .Lcell_patch
    cpi r19,5
    breq .Lcell_patch_encode
    cpi r19,3
    breq .Lcell_admit
    cpi r19,2
    breq .Lcell_baseline
    lds r21,cell_column
    tst r19
    breq .Lcell_cached
    jmp spy_sparse_oam_cell
.Lcell_cached:
    jmp spy_sparse_oam_cell_cached
.Lcell_baseline:
    jmp spy_sparse_oam_line
.Lcell_admit:
    ldi r24,lo8(spy_sparse_admit)
    ldi r25,hi8(spy_sparse_admit)
    jmp spy_sparse_row_admit
.Lcell_patch:
    jmp spy_sparse_patch_row
.Lcell_patch_encode:
    jmp spy_sparse_patch_encode
.section .text.spy_cell_batch,"ax",@progbits
.global spy_cell_batch
spy_cell_batch:
    SPARSE_ENTER
    mov r2,r18
    mov r3,r22
    mov r4,r20
    ldi r24,1
    ldi r22,0
    ldi r23,2
    ldi r20,lo8(spy_sparse_oam)
    ldi r21,hi8(spy_sparse_oam)
    clr r18
    ldi r19,1
    call SpiRamReadInto
    clr r6
    ldi r18,0x80
    mov r7,r18
    ldi r18,120
    mov r8,r18
    clr r10
    ldi r18,0x70
    mov r11,r18
.Lcell_batch_row:
    ldi r24,lo8(spy_sparse_admit)
    ldi r25,hi8(spy_sparse_admit)
    mov r18,r2
    mov r22,r3
    mov r20,r4
    call spy_sparse_row_admit
    tst r24
    SPARSE_FAR_NE .Lcell_batch_error
    clr r5
.Lcell_batch_cell:
    movw r24,r14
    mov r22,r3
    mov r20,r4
    mov r18,r2
    mov r21,r5
    call spy_sparse_oam_cell_cached
    tst r24
    SPARSE_FAR_NE .Lcell_batch_error
    inc r5
    ldi r18,32
    cp r5,r18
    SPARSE_FAR_NE .Lcell_batch_cell
    movw r22,r6
    ldi r24,1
    movw r20,r14
    ldi r18,lo8(272)
    ldi r19,hi8(272)
    call SpiRamWriteFrom
    movw r22,r6
    subi r22,lo8(-272)
    sbci r23,hi8(-272)
    ldi r24,1
    SPARSE_PTR r30,r31,277
    ld r20,Z
    call SpiRamWriteU8
    movw r22,r10
    ldi r24,1
    ldi r20,lo8(spy_sparse_admit)
    ldi r21,hi8(spy_sparse_admit)
    ldi r18,SPY_ADMIT_BYTES
    clr r19
    call SpiRamWriteFrom
    ldi r18,SPY_ADMIT_BYTES
    add r10,r18
    adc r11,r1
    ldi r18,lo8(273)
    ldi r19,hi8(273)
    add r6,r18
    adc r7,r19
    inc r2
    dec r8
    SPARSE_FAR_NE .Lcell_batch_row
    clr r24
    ldi r22,lo8(120*273)
    ldi r23,hi8(120*273)
    SPARSE_LEAVE
.Lcell_batch_error:
    clr r22
    clr r23
    SPARSE_LEAVE
