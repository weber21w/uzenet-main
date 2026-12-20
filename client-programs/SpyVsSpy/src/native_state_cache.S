#define spy_state_load spy_native_state_load_inner
#include "mode13_cache.S"
#undef spy_state_load
.section .text.spy_state_load,"ax",@progbits
.global spy_state_load
spy_state_load:
    call spy_native_state_load_inner
    sts spy_native_address_valid,r1
    ret
