#include <avr/io.h>
.section .bss
.global admission_row,admission_control
admission_row: .skip 1
admission_control: .skip 1
.section .text.main,"ax",@progbits
.global main,admission_ready,admission_done
main:
    cli
admission_ready:
    lds r18,admission_row
    mov r2,r18
    lds r18,admission_control
    mov r4,r18
    call spy_frame_build_admission
admission_done:
    rjmp admission_ready
