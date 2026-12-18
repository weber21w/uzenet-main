#include "../src/mux_warm_retained.h"
#define spy_mux_retained_field spy_mux_append_dispatch
#include "mux_retained_plan_fixture.S"
#undef spy_mux_retained_field
.section .text.spy_mux_append_dispatch,"ax",@progbits
.global spy_mux_append_dispatch
spy_mux_append_dispatch:
    lds r19,mux_retained_method
    cpi r19,2
    breq .Lappend_dispatch_try
    cpi r19,3
    breq .Lappend_dispatch_increment
    cpi r19,5
    breq .Lwarm_dispatch_prime
    cpi r19,4
    breq .Lappend_dispatch_guard
    jmp spy_mux_build_guard_retained_field
.Lappend_dispatch_try:
    ldi r24,lo8(SPY_MUX_WARM_BASE)
    ldi r25,hi8(SPY_MUX_WARM_BASE)
    jmp spy_mux_try_warm_retained_field
.Lappend_dispatch_increment:
    jmp spy_mux_warm_service_retained_field
.Lappend_dispatch_guard:
    jmp spy_mux_guard_plan

.Lwarm_dispatch_prime:
    jmp spy_mux_warm_prime
.section .text.spy_mux_warm_prime,"ax",@progbits
.global spy_mux_warm_prime
spy_mux_warm_prime:
    MUX_PLAN_PTR (SPY_MUX_PLAN_BASE+SPY_MUX_INITIAL)
    ldi r20,lo8(mux_prepare_cache)
    ldi r21,hi8(mux_prepare_cache)
    ldi r18,lo8(SPY_MUX_CACHE_BYTES+SPY_MUX_CACHE_GUARD)
    ldi r19,hi8(SPY_MUX_CACHE_BYTES+SPY_MUX_CACHE_GUARD)
    call SpiRamReadInto
    clr r24
    ret
