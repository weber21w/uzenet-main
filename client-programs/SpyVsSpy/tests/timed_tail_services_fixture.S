/* Test-only unbounded output digests, and explicit source-bus input binding.
 * FNV-1a64 hashes every record; counters are32-bit. No trace-capacity error
 * truncates source waits, nametable fills or palette fades.
 */
#include "source_resident_call_fixture.S"
#include "../src/source_abi.h"
#include "../src/timed_services.h"
.section .bss
.global spy_device_context,spy_banked_dma_buffer,spy_source_clock_context,spy_timed_nmi_context,spy_timed_ppu_high
spy_device_context: .skip SPY_DEVICE_BYTES
spy_banked_dma_buffer: .skip 16
spy_source_clock_context: .skip SPY_SOURCE_CLOCK_BYTES
spy_timed_nmi_context: .skip SPY_TIMED_NMI_BYTES
spy_timed_ppu_high: .skip 1
.global spy_source_phase_context,spy_phase_operation,spy_phase_value,spy_timed_services_context
spy_source_phase_context: .skip SPY_SOURCE_PHASE_BYTES
spy_phase_operation: .skip 1
spy_phase_value: .skip 1
spy_timed_services_context: .skip SPY_TIMED_SERVICES_BYTES
.global service_target,service_inputs,service_results,service_events,service_work_hash,service_bus_hash
service_target: .skip 2
service_inputs: .skip 4
service_results: .skip 5
service_events: .skip 2
service_work_hash: .skip 12
service_bus_hash: .skip 12
service_packet: .skip 10
.global service_pad_state,service_pad_start,service_pad_packet
/* live4, shift4, strobe, event index, event count; stream at SPI$18000. */
service_pad_state: .skip 11
service_pad_start: .skip 4
service_pad_packet: .skip 8
.section .text.test_timed_services,"ax",@progbits
.global test_timed_services
test_timed_services:
    SENTER
    lds r30,service_target
    lds r31,service_target+1
    lds r20,service_inputs
    lds r22,service_inputs+1
    lds r18,service_inputs+2
    lds r19,service_inputs+3
    movw r24,r14
    icall
    sts service_results,r22
    sts service_results+1,r23
    sts service_results+2,r20
    sts service_results+3,r18
    sts service_results+4,r19
    SLEAVE
.section .text.__wrap_spy_timed_nmi_apply_8066,"ax",@progbits
.global __wrap_spy_timed_nmi_apply_8066
__wrap_spy_timed_nmi_apply_8066:
    lds r18,service_events
    lds r19,service_events+1
    subi r18,lo8(-1)
    sbci r19,hi8(-1)
    sts service_events,r18
    sts service_events+1,r19
    jmp __real_spy_timed_nmi_apply_8066
.section .text.__wrap_spy_timed_service_instruction,"ax",@progbits
.global __wrap_spy_timed_service_instruction
__wrap_spy_timed_service_instruction:
    /* Production tails carry only elapsed clocks. Derive diagnostic output
     * fields here, from the native virtual accumulator; no runtime timing feed. */
    clr r22
    clr r23
    mov r24,r2
    sts service_packet,r22
    sts service_packet+1,r23
    sts service_packet+2,r20
    sts service_packet+3,r24
    push r20
    push r22
    push r23
    push r24
    push r30
    push r31
    lds r18,SPY_SOURCE_CLOCK_CONTEXT
    lds r19,SPY_SOURCE_CLOCK_CONTEXT+1
    lds r21,SPY_SOURCE_CLOCK_CONTEXT+2
    lds r24,SPY_SOURCE_CLOCK_CONTEXT+3
    sub r20,r11
    add r20,r13
    add r18,r20
    adc r19,r1
    adc r21,r1
    adc r24,r1
    sts service_packet+4,r18
    sts service_packet+5,r19
    sts service_packet+6,r21
    sts service_packet+7,r24
    ldi r24,lo8(service_work_hash)
    ldi r25,hi8(service_work_hash)
    ldi r22,lo8(service_packet)
    ldi r23,hi8(service_packet)
    ldi r20,8
    call .Lservice_hash
    pop r31
    pop r30
    pop r18
    pop r23
    pop r22
    pop r20
    mov r24,r18
    jmp __real_spy_timed_service_instruction
.section .text.__wrap_spy_source_io_time,"ax",@progbits
.global __wrap_spy_source_io_time
__wrap_spy_source_io_time:
    sts service_packet+4,r18
    sts service_packet+5,r22
    sts service_packet+6,r23
    tst r18
    brne .Lservice_bus_value
    clr r20
.Lservice_bus_value:
    sts service_packet+7,r20
    push r20
    push r22
    push r23
    push r30
    push r31
    lds r18,SPY_TIMED_NMI_CONTEXT+3
    sts service_packet+8,r18
    lds r18,SPY_TIMED_NMI_CONTEXT+4
    sts service_packet+9,r18
    .irp n,0,1,2,3
    lds r18,SPY_SOURCE_CLOCK_CONTEXT+\n
    sts service_packet+\n,r18
    .endr
    ldi r24,lo8(service_bus_hash)
    ldi r25,hi8(service_bus_hash)
    ldi r22,lo8(service_packet)
    ldi r23,hi8(service_packet)
    ldi r20,10
    call .Lservice_hash
    pop r31
    pop r30
    pop r23
    pop r22
    pop r20
    jmp __real_spy_source_io_time
.section .text.service_hash,"ax",@progbits
.macro HASH_MUL src,dst
    mul \src,r18
    add r0,r19
    adc r1,r20
    mov \dst,r0
    mov r19,r1
.endm
.Lservice_hash:
    .irp n,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,28,29
    push r\n
    .endr
    movw r28,r24
    movw r30,r22
    mov r22,r20
    .irp n,2,3,4,5,6,7,8,9
    ldd r\n,Y+(\n-2)
    .endr
    ldi r19,1
    ldd r18,Y+8
    add r18,r19
    std Y+8,r18
    .irp n,9,10,11
    ldd r18,Y+\n
    adc r18,r1
    std Y+\n,r18
    .endr
    ldi r18,0xb3
    clr r20
.Lservice_hash_byte:
    ld r21,Z+
    eor r2,r21
    clr r19
    HASH_MUL r2,r10
    HASH_MUL r3,r11
    HASH_MUL r4,r12
    HASH_MUL r5,r13
    HASH_MUL r6,r14
    HASH_MUL r7,r15
    HASH_MUL r8,r16
    HASH_MUL r9,r17
    add r11,r2
    adc r12,r3
    adc r13,r4
    adc r14,r5
    adc r15,r6
    adc r16,r7
    adc r17,r8
    add r15,r2
    adc r16,r3
    adc r17,r4
    movw r2,r10
    movw r4,r12
    movw r6,r14
    movw r8,r16
    dec r22
    breq .Lservice_hash_done
    rjmp .Lservice_hash_byte
.Lservice_hash_done:
    clr r1
    .irp n,2,3,4,5,6,7,8,9
    std Y+(\n-2),r\n
    .endr
    .irp n,29,28,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2
    pop r\n
    .endr
    ret
.section .text.spy_source_pad_bus,"ax",@progbits
.global spy_source_pad_bus
spy_source_pad_bus:
    push r20
    push r22
    push r23
    push r30
    push r31
    push r8
    push r9
    push r10
    push r11
    SENTER
    mov r12,r18
    mov r13,r20
    mov r16,r22
    call .Lservice_inputs
    tst r12
    breq .Lservice_pad_read
    lds r18,service_pad_state+8
    mov r19,r13
    andi r19,1
    sts service_pad_state+8,r19
    tst r18
    breq .Lservice_pad_write_done
    tst r19
    brne .Lservice_pad_write_done
    call .Lservice_latch
.Lservice_pad_write_done:
    clr r24
    rjmp .Lservice_pad_done
.Lservice_pad_read:
    lds r18,service_pad_state+8
    tst r18
    breq .Lservice_pad_shift
    call .Lservice_latch
.Lservice_pad_shift:
    andi r16,1
    ldi r30,lo8(service_pad_state+4)
    ldi r31,hi8(service_pad_state+4)
    add r30,r16
    adc r31,r1
    ld r18,Z
    clr r24
    sbrc r18,7
    ori r24,1
    lsl r18
    ori r18,1
    st Z,r18
    adiw r30,2
    ld r18,Z
    sbrc r18,7
    ori r24,2
    lsl r18
    ori r18,1
    st Z,r18
    ori r24,0x40
.Lservice_pad_done:
    clr r25
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop r31
    pop r30
    pop r23
    pop r22
    pop r20
    ret
.Lservice_latch:
    .irp n,0,1,2,3
    lds r18,service_pad_state+\n
    sts service_pad_state+4+\n,r18
    .endr
    ret
.Lservice_inputs:
    lds r18,service_pad_state+9
    lds r19,service_pad_state+10
    cp r18,r19
    brne .Lservice_have_input
    ret
.Lservice_have_input:
    mov r22,r18
    clr r23
    .rept 3
    lsl r22
    rol r23
    .endr
    subi r22,lo8(-0x8000)
    sbci r23,hi8(-0x8000)
    ldi r24,1
    ldi r20,lo8(service_pad_packet)
    ldi r21,hi8(service_pad_packet)
    ldi r18,8
    clr r19
    call SpiRamReadInto
    .irp n,8,9,10,11
    lds r18,SPY_SOURCE_CLOCK_CONTEXT+(\n-8)
    lds r19,service_pad_start+(\n-8)
    .if \n == 8
    sub r18,r19
    .else
    sbc r18,r19
    .endif
    mov r\n,r18
    .endr
    .irp n,8,9,10,11
    lds r18,service_pad_packet+(\n-8)
    .if \n == 8
    cp r8,r18
    .else
    cpc r\n,r18
    .endif
    .endr
    brlo .Lservice_inputs_done
    .irp n,0,1,2,3
    lds r18,service_pad_packet+4+\n
    sts service_pad_state+\n,r18
    .endr
    lds r18,service_pad_state+9
    inc r18
    sts service_pad_state+9,r18
    rjmp .Lservice_inputs
.Lservice_inputs_done:
    ret
