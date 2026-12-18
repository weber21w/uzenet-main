/* Original$8FF2 request wait and$910A counter wait. Batch only complete taken
 * iterations inside the existing proven quiet budget. No source edge, bus
 * operation or NMI can occur in an admitted batch. Preserve X/Y/C and all
 * source work clocks; never batch the terminal zero test.
 */
#include "source_abi.h"
#include "timed_world.h"
.section .text.spy_m13_wait_request,"ax",@progbits
.global spy_m13_wait_request,spy_m13_wait_counter
spy_m13_wait_request:
    lds r18,SPY_TIMED_NMI_CONTEXT+2
    tst r18
    brne .Lwait_none
    ZGET r18,7
    mov r21,r18
    andi r18,8
    breq .Lwait_none
    mov r20,r16
    lsr r20
    lsr r20
    lsr r20
    ldi r19,8
    rjmp .Lwait_batch
spy_m13_wait_counter:
    lds r18,SPY_TIMED_NMI_CONTEXT+2
    tst r18
    brne .Lwait_none
    ZGET r21,0x81
    tst r21
    breq .Lwait_none
    ldi r19,171
    mul r16,r19
    mov r20,r1
    clr r1
    lsr r20
    lsr r20
    ldi r19,6
.Lwait_batch:
    tst r20
    breq .Lwait_none
    push r8
    push r9
    push r12
    mov r8,r21
    mov r9,r19
    mov r12,r20
#ifdef SPY_BULK_TRACE
    call spy_m13_wait_trace
#endif
    mov r2,r8
    ldi r18,8
    cp r9,r18
    brne .Lwait_value
    mov r2,r18
.Lwait_value:
    mov r6,r2
    mul r12,r9
    mov r18,r0
    clr r1
    add r13,r18
    sub r16,r18
    pop r12
    pop r9
    pop r8
    ldi r24,1
    ret
.Lwait_none:
    clr r24
    ret
