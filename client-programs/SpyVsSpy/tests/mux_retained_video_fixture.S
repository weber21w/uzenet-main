/* Reuse the existing continuous inline-mixer raster fixture. Native cold
 * stages0 init/1 update/2 plan are selected before scanout is first armed.
 * This proves an updated retained image reaches pixels, not a live deadline.
 */
#define spy_mux_native_field spy_mux_retained_video_prepare
#include "mux_native_video_fixture.S"
#include "../src/sparse_admit.h"
#include "../src/sparse_retained.h"
.section .bss
.global spy_sparse_previous,spy_sparse_dirty_target,spy_sparse_dirty_mask,spy_sparse_admit,mux_retained_video_stage
spy_sparse_previous: .skip SPY_DIRTY_PREVIOUS_BYTES
spy_sparse_dirty_target: .skip 3
spy_sparse_dirty_mask: .skip 4
spy_sparse_admit: .skip SPY_ADMIT_BYTES
mux_retained_video_stage: .skip 1
.section .text.spy_mux_retained_video_prepare,"ax",@progbits
.global spy_mux_retained_video_prepare
spy_mux_retained_video_prepare:
    SPARSE_ENTER
    mov r3,r22
    mov r4,r20
    lds r18,mux_retained_video_stage
    cpi r18,2
    breq .Lretained_video_plan
    ldi r24,hh8(SPY_SPI_STATE+0x200)
    ldi r22,lo8(SPY_SPI_STATE+0x200)
    ldi r23,hi8(SPY_SPI_STATE+0x200)
    ldi r20,lo8(spy_sparse_oam)
    ldi r21,hi8(spy_sparse_oam)
    clr r18
    ldi r19,1
    call SpiRamReadInto
    movw r24,r14
    mov r22,r3
    mov r20,r4
    lds r18,mux_retained_video_stage
    tst r18
    brne .Lretained_video_update
    call spy_sparse_retained_init
    SPARSE_LEAVE
.Lretained_video_update:
    call spy_sparse_retained_update
    SPARSE_LEAVE
.Lretained_video_plan:
    movw r24,r14
    mov r22,r3
    mov r20,r4
    call spy_mux_retained_field
    SPARSE_LEAVE
