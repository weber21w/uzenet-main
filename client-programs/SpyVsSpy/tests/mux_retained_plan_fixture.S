#define spy_mux_foreground spy_sparse_retained_init
#define spy_mux_background_row spy_mux_retained_dispatch
#include "mux_foreground_fixture.S"
#include "../src/sparse_admit.h"
#include "../src/sparse_retained.h"
.section .bss
.global spy_sparse_previous,spy_sparse_dirty_target,spy_sparse_dirty_mask,spy_sparse_admit,mux_retained_method
spy_sparse_previous: .skip SPY_DIRTY_PREVIOUS_BYTES
spy_sparse_dirty_target: .skip 3
spy_sparse_dirty_mask: .skip 4
spy_sparse_admit: .skip SPY_ADMIT_BYTES
mux_retained_method: .skip 1
.section .text.spy_mux_retained_dispatch,"ax",@progbits
.global spy_mux_retained_dispatch
spy_mux_retained_dispatch:
    lds r19,mux_retained_method
    tst r19
    breq .Lretained_dispatch_update
    jmp spy_mux_retained_field
.Lretained_dispatch_update:
    jmp spy_sparse_retained_update
