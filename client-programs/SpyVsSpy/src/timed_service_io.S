/* Source-clocked foreground bus. r12=instruction clocks, r11=prepaid clocks.
 * Data access: addressr23:r22, PCr17:r16, writebyter20; r24=read, r25=status.
 * Retains source A/X/Y/C/NZ r2..r7 and address/write/Z; r11 changes on I/O.
 * Source graph has only $2000/1/2/6/7 and $4016 write/$4016/7 read accesses.
 * No nested source instruction executes before its final WORK callback.
 */
#include "source_abi.h"
#include "timed_services.h"
.section .text.spy_timed_service_instruction,"ax",@progbits
.global spy_timed_service_instruction
spy_timed_service_instruction:
    sub r20,r11
    clr r11
    jmp spy_work_instruction
.section .text.spy_timed_service_cpu_read,"ax",@progbits
.global spy_timed_service_cpu_read
spy_timed_service_cpu_read:
    cpi r23,0x20
    brlo .Lts_read_data
    cpi r23,0x80
    brsh .Lts_read_data
    ldi r18,0
    rjmp .Lts_io
.Lts_read_data:
    jmp spy_data_read
.section .text.spy_timed_service_cpu_write,"ax",@progbits
.global spy_timed_service_cpu_write
spy_timed_service_cpu_write:
    cpi r23,0x20
    brlo .Lts_write_data
    cpi r23,0x80
    brsh .Lts_write_data
    ldi r18,1
    rjmp .Lts_io
.Lts_write_data:
    jmp spy_data_write
.section .text.spy_timed_service_io,"ax",@progbits
.Lts_io:
    sts SPY_TIMED_NMI_CONTEXT+3,r16
    sts SPY_TIMED_NMI_CONTEXT+4,r17
    push r9
    push r10
    push r16
    push r17
    push r20
    push r22
    push r23
    push r30
    push r31
    mov r9,r18
    mov r10,r20
    mov r16,r22
    mov r17,r23
    sts spy_phase_operation,r1
    sts spy_phase_value,r20
    cpi r23,0x20
    brne .Lts_advance
    tst r9
    brne .Lts_write_phase
    cpi r22,2
    brne .Lts_advance
    ldi r18,3
    rjmp .Lts_set_operation
.Lts_write_phase:
    cpi r22,2
    brsh .Lts_advance
    mov r18,r22
    inc r18
.Lts_set_operation:
    sts spy_phase_operation,r18
.Lts_advance:
    mov r22,r12
    clr r23
    call spy_source_clock_advance
    sts spy_phase_operation,r1
    sts spy_phase_value,r1
    tst r24
    breq .Lts_have_time
    mov r25,r24
    rjmp .Lts_io_return
.Lts_have_time:
    mov r11,r12
    mov r22,r16
    mov r23,r17
    mov r20,r10
    cpi r17,0x40
    brne .Lts_ppu
    cpi r16,0x16
    breq .Lts_pad
    cpi r16,0x17
    brne .Lts_bad
    tst r9
    brne .Lts_bad
.Lts_pad:
    mov r18,r9
    call spy_source_io_time
    tst r24
    brne .Lts_bad_clock
    ldi r24,lo8(SPY_DEVICE_CONTEXT+SPY_DEVICE_APU)
    ldi r25,hi8(SPY_DEVICE_CONTEXT+SPY_DEVICE_APU)
    call spy_apu_bus_sync
    tst r24
    brne .Lts_bad_clock
    mov r22,r16
    mov r23,r17
    mov r20,r10
    mov r18,r9
    call spy_source_pad_bus
    rjmp .Lts_io_return
.Lts_ppu:
    tst r9
    brne .Lts_ppu_write
    call spy_action_io_read
    tst r25
    brne .Lts_io_return
    cpi r17,0x20
    brne .Lts_io_return
    cpi r16,2
    brne .Lts_io_return
    lds r24,SPY_SOURCE_PHASE_CONTEXT+SPY_PHASE_STATUS
    rjmp .Lts_io_return
.Lts_ppu_write:
    call spy_timed_ppu_write
    rjmp .Lts_io_return
.Lts_bad_clock:
    mov r25,r24
    rjmp .Lts_io_return
.Lts_bad:
    ldi r25,2
.Lts_io_return:
    pop r31
    pop r30
    pop r23
    pop r22
    pop r20
    pop r17
    pop r16
    pop r10
    pop r9
    ret
