/* Host-only call driver and OUTPUT bus trace. No input timing feed exists. */
#include "source_call_fixture.S"
#include "../src/source_abi.h"
#include "../src/timed_nmi.h"
.section .bss
.global spy_device_context,spy_banked_dma_buffer,spy_source_clock_context
.global spy_timed_nmi_context,spy_timed_ppu_high,snmi_count,snmi_packet
spy_device_context: .skip SPY_DEVICE_BYTES
spy_banked_dma_buffer: .skip 16
spy_source_clock_context: .skip SPY_SOURCE_CLOCK_BYTES
spy_timed_nmi_context: .skip SPY_TIMED_NMI_BYTES
spy_timed_ppu_high: .skip 1
snmi_count: .skip 2
snmi_packet: .skip 10
.section .text.__wrap_spy_source_io_time,"ax",@progbits
.global __wrap_spy_source_io_time
__wrap_spy_source_io_time:
    push r20
    push r22
    push r23
    push r30
    push r31
    SENTER
    sts snmi_packet+4,r18
    sts snmi_packet+5,r22
    sts snmi_packet+6,r23
    tst r18
    brne .Lsn_trace_value
    clr r20
.Lsn_trace_value:
    sts snmi_packet+7,r20
    lds r18,SPY_TIMED_NMI_CONTEXT+3
    sts snmi_packet+8,r18
    lds r18,SPY_TIMED_NMI_CONTEXT+4
    sts snmi_packet+9,r18
    lds r18,SPY_SOURCE_CLOCK_CONTEXT+0
    sts snmi_packet+0,r18
    lds r18,SPY_SOURCE_CLOCK_CONTEXT+1
    sts snmi_packet+1,r18
    lds r18,SPY_SOURCE_CLOCK_CONTEXT+2
    sts snmi_packet+2,r18
    lds r18,SPY_SOURCE_CLOCK_CONTEXT+3
    sts snmi_packet+3,r18
    lds r22,snmi_count
    lds r23,snmi_count+1
    cpi r23,8
    brsh .Lsn_trace_overflow
    movw r18,r22
    subi r18,lo8(-1)
    sbci r19,hi8(-1)
    sts snmi_count,r18
    sts snmi_count+1,r19
    movw r18,r22
    lsl r22
    rol r23
    .rept 3
    lsl r18
    rol r19
    .endr
    add r22,r18
    adc r23,r19
    subi r22,lo8(-0xb000)
    sbci r23,hi8(-0xb000)
    ldi r24,1
    ldi r20,lo8(snmi_packet)
    ldi r21,hi8(snmi_packet)
    ldi r18,10
    clr r19
    call SpiRamWriteFrom
    clr r24
    rjmp .Lsn_trace_return
.Lsn_trace_overflow:
    ldi r24,5
.Lsn_trace_return:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r31
    pop r30
    pop r23
    pop r22
    pop r20
    tst r24
    brne .Lsn_trace_failed
    jmp __real_spy_source_io_time
.Lsn_trace_failed:
    ret
