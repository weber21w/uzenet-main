/* The original NMI body/device adapter is exercised inside native OAM work.
 * NMI bus timestamps and its elapsed source cycles remain test oracle inputs;
 * this is not a production PPU phase or NMI-body clock provider.
 */
#define spy_work_instruction test_legacy_work
#include <timed_nmi_fixture.S>
#undef spy_work_instruction
#include "../src/source_clock.h"
.section .bss
.global spy_source_clock_context,oam_target,oam_source_a,oam_nmi_cycles
.global oam_work_count,oam_packet,oam_events
.global spy_banked_dma_buffer
spy_banked_dma_buffer: .skip 16
spy_source_clock_context: .skip SPY_SOURCE_CLOCK_BYTES
oam_target: .skip 2
oam_source_a: .skip 1
oam_nmi_cycles: .skip 2
oam_work_count: .skip 2
oam_packet: .skip 4
oam_events: .skip 1
.section .text.test_timed_oam_call,"ax",@progbits
.global test_timed_oam_call
test_timed_oam_call:
    SENTER
    lds r30,oam_target
    lds r31,oam_target+1
    lds r20,oam_source_a
    movw r24,r14
    icall
    SLEAVE
.section .text.__wrap_spy_work_instruction,"ax",@progbits
.global __wrap_spy_work_instruction
__wrap_spy_work_instruction:
    /* Archive the complete (PC, clocks, A) feed before event service. */
    push r30
    push r31
    SENTER
    mov r16,r22
    mov r17,r23
    mov r12,r20
    mov r13,r24
    sts oam_packet,r22
    sts oam_packet+1,r23
    sts oam_packet+2,r20
    sts oam_packet+3,r24
    lds r22,oam_work_count
    lds r23,oam_work_count+1
    movw r18,r22
    subi r18,lo8(-1)
    sbci r19,hi8(-1)
    sts oam_work_count,r18
    sts oam_work_count+1,r19
    lsl r22
    rol r23
    lsl r22
    rol r23
    subi r23,hi8(-0xc000)
    ldi r24,1
    ldi r20,lo8(oam_packet)
    ldi r21,hi8(oam_packet)
    ldi r18,4
    clr r19
    call SpiRamWriteFrom
    mov r22,r16
    mov r23,r17
    mov r20,r12
    mov r24,r13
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
    jmp __real_spy_work_instruction
.section .text.spy_source_clock_event,"ax",@progbits
.global spy_source_clock_event
spy_source_clock_event:
    movw r24,r14
    SENTER
    lds r18,oam_events
    inc r18
    sts oam_events,r18
    SCALL test_nmi_call
    tst r24
    brne .Loam_event_return
    lds r22,oam_nmi_cycles
    lds r23,oam_nmi_cycles+1
    call spy_source_clock_advance
.Loam_event_return:
    SLEAVE
.section .text.test_timed_nmi_interrupt,"ax",@progbits
.global test_timed_nmi_interrupt
test_timed_nmi_interrupt:
    /* The interrupt entry restores r24 along with every other GPR; its
     * result is the explicit status byte, not a normal function return. */
    call spy_nmi_interrupt_8066
    lds r24,spy_nmi_status
    ret
