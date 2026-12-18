/* Test-only timestamp provider. The linked device bus is production AVR code;
 * timestamps come from host original-CPU execution, never the AVR wall clock.
 * No status values are supplied. Each resulting 52-byte bus state is logged.
 */
#define spy_action_io_read test_unused_io_read
#define spy_action_io_write test_unused_io_write
#include "ending_fixture.S"
#undef spy_action_io_read
#undef spy_action_io_write
#include "../src/source_abi.h"
#include "../src/apu_bus.h"
.section .bss
.global bus_state,bus_target,bus_end_time,bus_io_count,bus_expected_count
bus_state: .skip SPY_APU_BUS_BYTES
bus_target: .skip 2
bus_end_time: .skip 4
bus_io_count: .skip 1
bus_expected_count: .skip 1
bus_packet: .skip 8
bus_output: .skip 2+SPY_APU_BUS_BYTES
.section .text.test_audio_bus_call,"ax",@progbits
.global test_audio_bus_call
test_audio_bus_call:
    SENTER
    lds r30,bus_target
    lds r31,bus_target+1
    icall
    tst r24
    brne .Labus_call_return
    lds r18,bus_io_count
    lds r19,bus_expected_count
    cp r18,r19
    breq .Labus_finish
    ldi r24,5
    rjmp .Labus_call_return
.Labus_finish:
    lds r18,bus_end_time
    lds r19,bus_end_time+1
    lds r20,bus_end_time+2
    lds r21,bus_end_time+3
    ldi r24,lo8(bus_state)
    ldi r25,hi8(bus_state)
    call spy_apu_bus_sync
.Labus_call_return:
    SLEAVE

.macro IO name,target
.section .text.\name,"ax",@progbits
.global \name
\name:
    push r20
    push r22
    push r23
    push r30
    push r31
    call \target
    pop r31
    pop r30
    pop r23
    pop r22
    pop r20
    ret
.endm
IO spy_action_io_read,.Labus_read
IO spy_action_io_write,.Labus_write
.section .text.test_audio_bus_io,"ax",@progbits
.Labus_read:
    SENTER
    clr r13
    call .Labus_io
    SLEAVE
.Labus_write:
    SENTER
    ldi r18,1
    mov r13,r18
    call .Labus_io
    SLEAVE
.Labus_io:
    mov r12,r20
    mov r16,r22
    mov r17,r23
    lds r18,bus_io_count
    lds r19,bus_expected_count
    cp r18,r19
    brlo .Labus_packet
    rjmp .Labus_bad
.Labus_packet:
    mov r22,r18
    clr r23
    lsl r22
    rol r23
    lsl r22
    rol r23
    lsl r22
    rol r23
    subi r22,lo8(-0xb000)
    sbci r23,hi8(-0xb000)
    ldi r24,1
    ldi r20,lo8(bus_packet)
    ldi r21,hi8(bus_packet)
    ldi r18,8
    clr r19
    call SpiRamReadInto
    lds r18,bus_packet+4
    cp r18,r13
    SJNE .Labus_bad
    lds r18,bus_packet+5
    cp r18,r16
    SJNE .Labus_bad
    lds r18,bus_packet+6
    cp r18,r17
    SJNE .Labus_bad
    tst r13
    breq .Labus_read_data
    lds r18,bus_packet+7
    cp r18,r12
    SJNE .Labus_bad
    mov r26,r12
    rjmp .Labus_time
.Labus_read_data:
    lds r26,bus_packet+7
.Labus_time:
    lds r18,bus_packet
    lds r19,bus_packet+1
    lds r20,bus_packet+2
    lds r21,bus_packet+3
    mov r22,r16
    mov r23,r17
    ldi r24,lo8(bus_state)
    ldi r25,hi8(bus_state)
    tst r13
    brne .Labus_bus_write
    call spy_apu_bus_read
    mov r13,r22
    rjmp .Labus_record
.Labus_bus_write:
    cpi r23,0x20
    breq .Labus_ppu_control
    call spy_apu_bus_write
    rjmp .Labus_write_result
.Labus_ppu_control:
    /* PPUCTRL is forwarded only as an observed source boundary here. */
    call spy_apu_bus_sync
.Labus_write_result:
    clr r13
.Labus_record:
    mov r12,r24
    sts bus_output,r24
    sts bus_output+1,r13
    ldi r26,lo8(bus_state)
    ldi r27,hi8(bus_state)
    ldi r30,lo8(bus_output+2)
    ldi r31,hi8(bus_output+2)
    ldi r18,SPY_APU_BUS_BYTES
.Labus_copy:
    ld r19,X+
    st Z+,r19
    dec r18
    brne .Labus_copy
    lds r18,bus_io_count
    ldi r19,54
    mul r18,r19
    movw r22,r0
    clr r1
    subi r22,lo8(-0xb400)
    sbci r23,hi8(-0xb400)
    ldi r24,1
    ldi r20,lo8(bus_output)
    ldi r21,hi8(bus_output)
    ldi r18,54
    clr r19
    call SpiRamWriteFrom
    lds r18,bus_io_count
    inc r18
    sts bus_io_count,r18
    mov r25,r12
    mov r24,r13
    ret
.Labus_bad:
    ldi r25,5
    clr r24
    ret
