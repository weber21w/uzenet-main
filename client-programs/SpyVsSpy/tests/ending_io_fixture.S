/* Test-only source I/O adapter; no production audio/work binding. */
.section .bss
.global action_apu_seed,action_io_count
action_apu_seed: .skip 1
action_io_count: .skip 2

.section .text.spy_action_io_read,"ax",@progbits
.global spy_action_io_read
spy_action_io_read:
    push r20
    lds r20,action_apu_seed
    ldi r21,0
    call .Laction_log
    pop r20
    lds r24,action_apu_seed
    ret
.section .text.spy_action_io_write,"ax",@progbits
.global spy_action_io_write
spy_action_io_write:
    ldi r21,1
    rjmp .Laction_log
.section .text.action_io_log,"ax",@progbits
.Laction_log:
    push r16
    push r17
    push r20
    push r22
    push r23
    mov r16,r22
    mov r17,r23
    mov r19,r20
    lds r22,action_io_count
    lds r23,action_io_count+1
    cpi r23,3
    brsh .Laction_overflow
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    sts action_io_count,r22
    sts action_io_count+1,r23
    subi r22,1
    sbci r23,0
    lsl r22
    rol r23
    lsl r22
    rol r23
    subi r22,lo8(-0xa400)
    sbci r23,hi8(-0xa400)
    ldi r24,1
    mov r20,r21
    call SpiRamWriteU8
    inc r22
    mov r20,r16
    call SpiRamWriteU8
    inc r22
    mov r20,r17
    call SpiRamWriteU8
    inc r22
    mov r20,r19
    call SpiRamWriteU8
    clr r25
    rjmp .Laction_log_return
.Laction_overflow:
    ldi r25,2
.Laction_log_return:
    pop r23
    pop r22
    pop r20
    pop r17
    pop r16
    ret
