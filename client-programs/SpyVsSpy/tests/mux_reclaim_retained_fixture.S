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
    cpi r19,4
    breq .Lappend_dispatch_guard
    jmp spy_mux_build_guard_retained_field
.Lappend_dispatch_try:
    jmp spy_mux_reclaim_retained_field
.Lappend_dispatch_increment:
    jmp spy_mux_reclaim_increment_retained_field
.Lappend_dispatch_guard:
    jmp spy_mux_guard_plan
