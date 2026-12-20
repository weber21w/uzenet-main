/* Establish the old guarded plan in stage0, then update source/retained data
 * in stage1 and increment its cache plan in stage2, before first scanout. */
#define spy_sparse_retained_init spy_mux_append_video_init
#define spy_mux_retained_field spy_mux_append_video_update
#define spy_mux_cache_reset spy_mux_warm_cache_reset_gate
#include "mux_retained_video_fixture.S"
#undef spy_mux_cache_reset
#undef spy_sparse_retained_init
#undef spy_mux_retained_field
.section .bss
.global mux_append_video_mode
mux_append_video_mode: .skip 1
.global mux_warm_cache_ready
mux_warm_cache_ready: .skip 1
.section .text.spy_mux_append_video_init,"ax",@progbits
.global spy_mux_append_video_init
spy_mux_append_video_init:
    SPARSE_ENTER
    mov r3,r22
    mov r4,r20
    call spy_sparse_retained_init
    tst r24
    brne .Lappend_video_init_return
    movw r24,r14
    mov r22,r3
    mov r20,r4
    call spy_mux_build_guard_retained_field
.Lappend_video_init_return:
    SPARSE_LEAVE
.section .text.spy_mux_append_video_update,"ax",@progbits
.global spy_mux_append_video_update
spy_mux_append_video_update:
    SPARSE_ENTER
    mov r3,r22
    mov r4,r20
    /* The source producer has used cold scratch. Prime the old native cache
     * now to prove service preserves it; fast arming must not reload it again.
     * This fixture priming is outside the warm service's own clock measure. */
    call spy_mux_cache_reset
    movw r24,r14
    mov r22,r3
    mov r20,r4
    call spy_mux_warm_service_retained_field
    sts mux_append_video_mode,r20
    clr r18
    tst r24
    brne .Lwarm_cache_ready_store
    cpi r20,2
    brsh .Lwarm_cache_ready_store
    ldi r18,1
.Lwarm_cache_ready_store:
    sts mux_warm_cache_ready,r18
    SPARSE_LEAVE
.section .text.spy_mux_warm_cache_reset_gate,"ax",@progbits
.global spy_mux_warm_cache_reset_gate
spy_mux_warm_cache_reset_gate:
    lds r24,mux_warm_cache_ready
    tst r24
    breq .Lwarm_cache_reset
    sts mux_warm_cache_ready,r1
    ret
.Lwarm_cache_reset:
    call spy_mux_cache_reset
    ret
