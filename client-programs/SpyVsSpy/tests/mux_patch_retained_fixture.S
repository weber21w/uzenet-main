#define spy_mux_retained_field spy_mux_patch_dispatch
#include "mux_retained_plan_fixture.S"
#undef spy_mux_retained_field
.section .text.spy_mux_patch_dispatch,"ax",@progbits
.global spy_mux_patch_dispatch
spy_mux_patch_dispatch:
    lds r19,mux_retained_method
    cpi r19,2
    breq .Lpatch_fixture_try
    cpi r19,3
    breq .Lpatch_fixture_update
    jmp spy_mux_retained_field
.Lpatch_fixture_try:
    jmp spy_mux_try_patch_retained
.Lpatch_fixture_update:
    jmp spy_mux_update_retained_field
