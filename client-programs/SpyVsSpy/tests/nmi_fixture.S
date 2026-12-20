/* Test-only source-time oracle. Native device code computes APU status.
 * The packet feed supplies times and checks requested operation/address/data;
 * it never supplies a read result. No production scheduler is defined here.
 */
#define spy_action_io_read test_unused_io_read
#define spy_action_io_write test_unused_io_write
#include "../data/tests/nmi/nmi_base_fixture.S"
#undef spy_action_io_read
#undef spy_action_io_write
#include "../src/source_abi.h"
#include "../src/source_devices.h"
.section .bss
.global spy_device_context,spy_nmi_status,nmi_target,nmi_end_time,nmi_io_count,nmi_expected_count
spy_device_context: .skip SPY_DEVICE_BYTES
spy_nmi_status: .skip 1
nmi_target: .skip 2
nmi_end_time: .skip 4
nmi_io_count: .skip 1
nmi_expected_count: .skip 1
nmi_packet: .skip 8
.global device_request,device_value
device_request: .skip 4 /* address (LE), write byte, kind */
device_value: .skip 1
.section .text.test_device_call,"ax",@progbits
.global test_device_call
test_device_call:
    SENTER
    lds r22,device_request
    lds r23,device_request+1
    lds r20,device_request+2
    lds r18,device_request+3
    tst r18
    breq .Lnmitest_read
    call spy_action_io_write
    rjmp .Lnmitest_result
.Lnmitest_read:
    call spy_action_io_read
.Lnmitest_result:
    sts device_value,r24
    mov r24,r25
    SLEAVE
.section .text.test_nmi_call,"ax",@progbits
.global test_nmi_call
test_nmi_call:
    SENTER
    lds r30,nmi_target
    lds r31,nmi_target+1
    icall
    tst r24
    brne .Lnmitest_return
    lds r18,nmi_io_count
    lds r19,nmi_expected_count
    cp r18,r19
    breq .Lnmitest_finish
    ldi r24,5
    rjmp .Lnmitest_return
.Lnmitest_finish:
    lds r18,nmi_end_time
    lds r19,nmi_end_time+1
    lds r20,nmi_end_time+2
    lds r21,nmi_end_time+3
    ldi r24,lo8(spy_device_context+SPY_DEVICE_APU)
    ldi r25,hi8(spy_device_context+SPY_DEVICE_APU)
    call spy_apu_bus_sync
.Lnmitest_return:
    SLEAVE
.section .text.spy_source_io_time,"ax",@progbits
.global spy_source_io_time
spy_source_io_time:
    push r22
    push r23
    push r30
    push r31
    SENTER
    mov r16,r18
    mov r17,r20
    mov r14,r22
    mov r15,r23
    lds r18,nmi_io_count
    lds r19,nmi_expected_count
    cp r18,r19
    brlo .Lnmitest_packet
    rjmp .Lnmitest_bad
.Lnmitest_packet:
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
    ldi r20,lo8(nmi_packet)
    ldi r21,hi8(nmi_packet)
    ldi r18,8
    clr r19
    call SpiRamReadInto
    lds r18,nmi_packet+4
    cp r18,r16
    brne .Lnmitest_bad
    lds r18,nmi_packet+5
    cp r18,r14
    brne .Lnmitest_bad
    lds r18,nmi_packet+6
    cp r18,r15
    brne .Lnmitest_bad
    tst r16
    breq .Lnmitest_time
    lds r18,nmi_packet+7
    cp r18,r17
    brne .Lnmitest_bad
.Lnmitest_time:
    lds r18,nmi_io_count
    inc r18
    sts nmi_io_count,r18
    lds r18,nmi_packet
    lds r19,nmi_packet+1
    lds r20,nmi_packet+2
    lds r21,nmi_packet+3
    lds r26,nmi_packet+7
    clr r24
    rjmp .Lnmitest_time_return
.Lnmitest_bad:
    ldi r24,5
.Lnmitest_time_return:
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
    ret
