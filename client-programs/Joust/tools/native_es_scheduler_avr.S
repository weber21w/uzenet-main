/* Event delay encodings and descending scheduler. Active handlers remain C.
 * An expired timer decodes its routine but dispatch waits until the next tick. */
#include "joust_asm_offsets.h"
#include "native_packed_flags_avr.inc"
.macro ESPTR offset,index
    JP_OFFSET \offset
    ldi r30,lo8(ram+(.JPoffset))
    ldi r31,hi8(ram+(.JPoffset))
    add r30,\index
    adc r31,r1
.endm
.macro ESFUNC name
    .section .text.\name,"ax",@progbits
    .global \name
    .type \name,@function
\name:
.endm
.macro ESEND name
    .size \name,.-\name
.endm
ESFUNC GetESSchedulerStartSlot
    ldi r24,17
    ret
ESEND GetESSchedulerStartSlot
ESFUNC GetCancelledESRoutineIndex
    clr r24
    ret
ESEND GetCancelledESRoutineIndex
ESFUNC ESRoutineIndexIsDelayed
    lsl r24
    clr r24
    adc r24,r1
    ret
ESEND ESRoutineIndexIsDelayed
ESFUNC EncodeESNextRoutineDelayIndex
    com r24
    ret
ESEND EncodeESNextRoutineDelayIndex
ESFUNC EncodeESThisRoutineDelayIndex
    neg r24
    ret
ESEND EncodeESThisRoutineDelayIndex
ESFUNC DecodeESDelayedRoutineIndex
    neg r24
    ret
ESEND DecodeESDelayedRoutineIndex
ESFUNC StepESRoutineTimer
    dec r24
    ret
ESEND StepESRoutineTimer
ESFUNC ESDelayTimerExpired
    tst r24
    ldi r24,1
    breq 1f
    clr r24
1:  ret
ESEND ESDelayTimerExpired
ESFUNC CancelESRoutine
    ESPTR JO_ESRoutineIndex,r24
    st Z,r1
    ret
ESEND CancelESRoutine
ESFUNC ScheduleNextESRoutine
    ESPTR JO_ESRoutineTimer,r24
    st Z,r22
    ESPTR JO_ESRoutineIndex,r24
    ld r18,Z
    com r18
    st Z,r18
    ret
ESEND ScheduleNextESRoutine
ESFUNC ScheduleThisRoutineAgainAfterDelay
    ESPTR JO_ESRoutineTimer,r24
    st Z,r22
    ESPTR JO_ESRoutineIndex,r24
    ld r18,Z
    neg r18
    st Z,r18
    ret
ESEND ScheduleThisRoutineAgainAfterDelay
ESFUNC ESRoutineScheduler
    lds r18,ram+JO_IncrementingRandSeed
    inc r18
    sts ram+JO_IncrementingRandSeed,r18
    push r16
    ldi r16,17
.ESslot:
    ESPTR JO_ESRoutineIndex,r16
    ld r22,Z
    tst r22
    breq .ESnext
    sbrs r22,7
    rjmp .ESactive
    ESPTR JO_ESRoutineTimer,r16
    ld r18,Z
    dec r18
    st Z,r18
    brne .ESnext
    neg r22
    ESPTR JO_ESRoutineIndex,r16
    st Z,r22
    rjmp .ESnext
.ESactive:
    mov r24,r16
    call RunActiveESRoutine
.ESnext:
    subi r16,1
    brcc .ESslot
    pop r16
    ret
ESEND ESRoutineScheduler
