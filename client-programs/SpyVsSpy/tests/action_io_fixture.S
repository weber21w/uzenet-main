/* Test-only source I/O adapter; no production audio/work binding. */
.section .bss
.global action_apu_seed,action_io_count
action_apu_seed: .skip 1
action_io_count: .skip 1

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
    lds r18,action_io_count
    cpi r18,64
    brsh .Laction_overflow
    mov r22,r18
    inc r18
    sts action_io_count,r18
    lsl r22
    lsl r22
    ldi r23,0xa4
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
