#include <avr/io.h>
.section .bss
.global repeat_workspace,repeat_guard,repeat_length,repeat_result
repeat_workspace: .skip 278
repeat_guard: .skip 16
repeat_length: .skip 1
repeat_result: .skip 3
.section .text.main,"ax",@progbits
.global main,repeat_ready,repeat_run,repeat_done
main:
    cli
repeat_ready:
    nop
repeat_run:
    ldi r24,lo8(repeat_workspace)
    ldi r25,hi8(repeat_workspace)
    lds r22,repeat_length
    call spy_sparse_repeat
    sts repeat_result,r24
    sts repeat_result+1,r22
    sts repeat_result+2,r23
repeat_done:
    rjmp repeat_run
