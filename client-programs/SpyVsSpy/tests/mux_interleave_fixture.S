#include <avr/io.h>
.section .bss
.global mux_interleave_guard_before,mux_interleave_workspace,mux_interleave_guard_after
.global mux_interleave_count,mux_interleave_status,mux_interleave_length
mux_interleave_guard_before: .skip 16
mux_interleave_workspace: .skip 278
mux_interleave_guard_after: .skip 16
mux_interleave_count: .skip 1
mux_interleave_status: .skip 1
mux_interleave_length: .skip 1
.section .text.main,"ax",@progbits
.global main,mux_interleave_ready,mux_interleave_run,mux_interleave_done
main:
    cli
mux_interleave_ready:
    nop
mux_interleave_run:
    ldi r24,lo8(mux_interleave_workspace)
    ldi r25,hi8(mux_interleave_workspace)
    lds r22,mux_interleave_count
    call spy_mux_interleave
    sts mux_interleave_status,r24
    sts mux_interleave_length,r22
mux_interleave_done:
    rjmp mux_interleave_run
