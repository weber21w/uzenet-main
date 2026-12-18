/* Retain and incrementally recompose a complete original-identity image.
 * r25:r24=278-byte disposable workspace, r22=PPUCTRL,r20=PPUMASK.
 * Caller supplies stable local spy_sparse_oam[256] and current SPI NTs.
 * init: compose all240 rows. update: native field masks, only dirty rows/cells.
 * r24=status0/1 invalid record/child error; r23:r22=rows composed (0 on error).
 * Preserve r2-r17/Y/r1=0. Own SPI and blanked cache scratch. This allocation
 * requires RAM through SPY_RETAIN_END; code stays resident. It does not publish
 * a raster field or establish active deadlines. Header remains invalid on an
 * incomplete operation; source-history snapshot advances only after all rows.
 */
#include "sparse_config.h"
#include "sparse_retained.h"
.macro RETAIN_ADDR offset
    ldi r22,lo8(\offset)
    ldi r23,hi8(\offset)
    ldi r24,hh8(\offset)
.endm
.section .text.spy_sparse_retained_init,"ax",@progbits
.global spy_sparse_retained_init
spy_sparse_retained_init:
    SPARSE_ENTER
    mov r3,r22
    mov r4,r20
    rcall .Lretain_invalidate
    clr r2
.Lretain_init_row:
    movw r24,r14
    mov r18,r2
    mov r22,r3
    mov r20,r4
    call spy_sparse_oam_line
    tst r24
    SPARSE_FAR_NE .Lretain_failure
    rcall .Lretain_store_row
    inc r2
    ldi r18,240
    cp r2,r18
    brlo .Lretain_init_row
    rcall .Lretain_snapshot
    rcall .Lretain_publish
    ldi r22,240
    clr r23
    clr r24
    SPARSE_LEAVE
/* Helpers live in the init section, retained by update's references. */
.Lretain_failure:
    ldi r24,1
    clr r22
    clr r23
    SPARSE_LEAVE
.Lretain_invalidate:
    RETAIN_ADDR SPY_RETAIN_BASE
    clr r20
    call SpiRamWriteU8
    ret
.Lretain_slot_address:
    /* r2*128 plus fixed base, with a full 24-bit result. */
    mov r23,r2
    clr r22
    lsr r23
    ror r22
    clr r24
    subi r22,lo8(-(SPY_RETAIN_SLOTS))
    sbci r23,hi8(-(SPY_RETAIN_SLOTS))
    sbci r24,hh8(-(SPY_RETAIN_SLOTS))
    ret
.Lretain_store_row:
    mov r17,r22
    rcall .Lretain_slot_address
    movw r20,r14
    mov r18,r17
    clr r19
    call SpiRamWriteFrom
    SPARSE_PTR r30,r31,277
    ld r18,Z
    SPARSE_PTR r30,r31,272
    st Z+,r18
    st Z,r17
    rcall .Lretain_slot_address
    subi r22,lo8(-SPY_RETAIN_SELECTOR)
    sbci r23,hi8(-SPY_RETAIN_SELECTOR)
    sbci r24,hh8(-SPY_RETAIN_SELECTOR)
    SPARSE_PTR r20,r21,256
    ldi r18,18
    clr r19
    call SpiRamWriteFrom
    ret
.Lretain_descriptor:
    ldi r18,lo8(SPY_RETAIN_OLD_NT)
    sts spy_sparse_previous,r18
    ldi r18,hi8(SPY_RETAIN_OLD_NT)
    sts spy_sparse_previous+1,r18
    ldi r18,hh8(SPY_RETAIN_OLD_NT)
    sts spy_sparse_previous+2,r18
    ldi r18,lo8(SPY_RETAIN_OLD_OAM)
    sts spy_sparse_previous+3,r18
    ldi r18,hi8(SPY_RETAIN_OLD_OAM)
    sts spy_sparse_previous+4,r18
    ldi r18,hh8(SPY_RETAIN_OLD_OAM)
    sts spy_sparse_previous+5,r18
    ldi r18,lo8(SPY_RETAIN_DIRTY_BASE)
    sts spy_sparse_dirty_target,r18
    ldi r18,hi8(SPY_RETAIN_DIRTY_BASE)
    sts spy_sparse_dirty_target+1,r18
    ldi r18,hh8(SPY_RETAIN_DIRTY_BASE)
    sts spy_sparse_dirty_target+2,r18
    ret
.Lretain_snapshot:
    clr r5
.Lretain_snapshot_page:
    ldi r22,lo8(SPY_PPU_NAMETABLES)
    ldi r23,hi8(SPY_PPU_NAMETABLES)
    add r23,r5
    ldi r24,hh8(SPY_PPU_NAMETABLES)
    adc r24,r1
    movw r20,r14
    clr r18
    ldi r19,1
    call SpiRamReadInto
    RETAIN_ADDR SPY_RETAIN_OLD_NT
    add r23,r5
    adc r24,r1
    movw r20,r14
    clr r18
    ldi r19,1
    call SpiRamWriteFrom
    inc r5
    ldi r18,8
    cp r5,r18
    brlo .Lretain_snapshot_page
    RETAIN_ADDR SPY_RETAIN_OLD_OAM
    ldi r20,lo8(spy_sparse_oam)
    ldi r21,hi8(spy_sparse_oam)
    clr r18
    ldi r19,1
    call SpiRamWriteFrom
    rcall .Lretain_descriptor
    sts spy_sparse_previous+6,r3
    sts spy_sparse_previous+7,r4
    ret
.Lretain_publish:
    movw r30,r14
    ldi r18,32
.Lretain_clear_header:
    st Z+,r1
    dec r18
    brne .Lretain_clear_header
    movw r28,r14
    ldi r18,1
    std Y+4,r18
    std Y+5,r3
    std Y+6,r4
    ldi r18,240
    std Y+8,r18
    ldi r18,128
    std Y+10,r18
    RETAIN_ADDR (SPY_RETAIN_BASE+4)
    movw r20,r14
    subi r20,lo8(-4)
    sbci r21,hi8(-4)
    ldi r18,28
    clr r19
    call SpiRamWriteFrom
    movw r28,r14
    ldi r18,'S'
    st Y,r18
    ldi r18,'R'
    std Y+1,r18
    ldi r18,'T'
    std Y+2,r18
    ldi r18,'P'
    std Y+3,r18
    RETAIN_ADDR SPY_RETAIN_BASE
    movw r20,r14
    ldi r18,4
    clr r19
    call SpiRamWriteFrom
    ret
.section .text.spy_sparse_retained_update,"ax",@progbits
.global spy_sparse_retained_update
spy_sparse_retained_update:
    SPARSE_ENTER
    mov r3,r22
    mov r4,r20
    RETAIN_ADDR SPY_RETAIN_BASE
    movw r20,r14
    ldi r18,32
    clr r19
    call SpiRamReadInto
    movw r30,r14
    ld r18,Z+
    cpi r18,'S'
    SPARSE_FAR_NE .Lretain_update_failure
    ld r18,Z+
    cpi r18,'R'
    SPARSE_FAR_NE .Lretain_update_failure
    ld r18,Z+
    cpi r18,'T'
    SPARSE_FAR_NE .Lretain_update_failure
    ld r18,Z+
    cpi r18,'P'
    SPARSE_FAR_NE .Lretain_update_failure
    ld r18,Z
    cpi r18,1
    SPARSE_FAR_NE .Lretain_update_failure
    rcall .Lretain_descriptor
    SPARSE_PTR r30,r31,5
    ld r18,Z+
    sts spy_sparse_previous+6,r18
    ld r18,Z
    sts spy_sparse_previous+7,r18
    rcall .Lretain_invalidate
    movw r24,r14
    mov r22,r3
    mov r20,r4
    call spy_sparse_dirty_field
    tst r24
    SPARSE_FAR_NE .Lretain_update_failure
    clr r2
    clr r16
.Lretain_update_row:
    RETAIN_ADDR SPY_RETAIN_DIRTY_BASE
    mov r18,r2
    clr r19
    lsl r18
    rol r19
    lsl r18
    rol r19
    add r22,r18
    adc r23,r19
    adc r24,r1
    ldi r20,lo8(spy_sparse_dirty_mask)
    ldi r21,hi8(spy_sparse_dirty_mask)
    ldi r18,4
    clr r19
    call SpiRamReadInto
    lds r6,spy_sparse_dirty_mask
    lds r7,spy_sparse_dirty_mask+1
    lds r8,spy_sparse_dirty_mask+2
    lds r9,spy_sparse_dirty_mask+3
    mov r18,r6
    or r18,r7
    or r18,r8
    or r18,r9
    SPARSE_FAR_EQ .Lretain_update_next
    mov r18,r6
    and r18,r7
    and r18,r8
    and r18,r9
    inc r18
    SPARSE_FAR_EQ .Lretain_update_full_row
    rcall .Lretain_slot_address
    subi r22,lo8(-SPY_RETAIN_SELECTOR)
    sbci r23,hi8(-SPY_RETAIN_SELECTOR)
    sbci r24,hh8(-SPY_RETAIN_SELECTOR)
    SPARSE_PTR r20,r21,256
    ldi r18,18
    clr r19
    call SpiRamReadInto
    SPARSE_PTR r30,r31,272
    ld r18,Z+
    cpi r18,9
    SPARSE_FAR_HS .Lretain_update_failure
    SPARSE_PTR r26,r27,277
    st X,r18
    ld r17,Z
    mov r18,r17
    cpi r18,68
    brlo .Lretain_update_failure
    cpi r18,101
    brsh .Lretain_update_failure
    rcall .Lretain_slot_address
    movw r20,r14
    mov r18,r17
    clr r19
    call SpiRamReadInto
    movw r24,r14
    mov r22,r17
    call spy_sparse_decode
    tst r24
    brne .Lretain_update_failure
    movw r24,r14
    mov r18,r2
    mov r22,r3
    mov r20,r4
    call spy_sparse_patch_encode
    rjmp .Lretain_update_composed
.Lretain_update_full_row:
    movw r24,r14
    mov r18,r2
    mov r22,r3
    mov r20,r4
    call spy_sparse_oam_line
.Lretain_update_composed:
    tst r24
    brne .Lretain_update_failure
    rcall .Lretain_store_row
    inc r16
.Lretain_update_next:
    inc r2
    ldi r18,240
    cp r2,r18
    SPARSE_FAR_NE .Lretain_update_row
    rcall .Lretain_snapshot
    rcall .Lretain_publish
    mov r22,r16
    clr r23
    clr r24
    SPARSE_LEAVE
.Lretain_update_failure:
    ldi r24,1
    clr r22
    clr r23
    SPARSE_LEAVE
