/* A second, exact shared-row lifetime fallback after classic streaming fails.
 * The failed complete build has already published a complete MFGS snapshot.
 */
#include "sparse_config.h"
#include "mux_unique_stream.h"
.section .text.spy_mux_unique_request,"ax",@progbits
.global spy_mux_unique_request
spy_mux_unique_request:
    ldi r24,2
    ret
#define spy_mux_native_field spy_mux_unique_request
#define spy_mux_complete_field spy_mux_unique_fallback
#define spy_mux_complete_field_publish spy_mux_unique_fallback_publish
#define spy_mux_stream_init spy_mux_unique_init
#define spy_mux_stream_row spy_mux_unique_stream_row
#define spy_mux_background_row spy_mux_retained_background_row
#include "mux_complete_field.S"
#undef spy_mux_stream_init
#undef spy_mux_complete_field
.section .text.spy_mux_unique_retained_field,"ax",@progbits
.global spy_mux_unique_retained_field
spy_mux_unique_retained_field:
    SPARSE_ENTER
    mov r3,r22
    mov r4,r20
    call spy_mux_retained_field
    cpi r24,2
    brne .Lunique_field_return
    movw r24,r14
    mov r22,r3
    mov r20,r4
    call spy_mux_unique_fallback
    tst r24
    brne .Lunique_field_return
    MUX_PLAN_PTR (SPY_MUX_PLAN_BASE+55)
    ldi r20,2
    call SpiRamWriteU8
    ldi r22,lo8(SPY_MUX_PLAN_BYTES)
    ldi r23,hi8(SPY_MUX_PLAN_BYTES)
    clr r24
.Lunique_field_return:
    SPARSE_LEAVE
