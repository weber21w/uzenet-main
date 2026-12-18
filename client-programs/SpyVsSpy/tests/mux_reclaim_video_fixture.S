/* Establish the old guarded plan in stage0, then update source/retained data
 * in stage1 and increment its cache plan in stage2, before first scanout. */
#define spy_sparse_retained_init spy_mux_append_video_init
#define spy_mux_retained_field spy_mux_append_video_update
#include "mux_retained_video_fixture.S"
#undef spy_sparse_retained_init
#undef spy_mux_retained_field
.section .bss
.global mux_append_video_mode
mux_append_video_mode: .skip 1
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
    call spy_mux_reclaim_increment_retained_field
    sts mux_append_video_mode,r20
    ret
