/* Test-only compact pad schedule derived from original poll counts. */
#include "ending_fixture.S"
.section .progmem.ending_control_schedule,"a",@progbits
.Lpoll_thresholds:
    .word SPY_DELAY_0,SPY_DELAY_1,SPY_DELAY_2,SPY_DELAY_3
.section .text.ending_control_sample,"ax",@progbits
.global __wrap_spy_gfx_sample
__wrap_spy_gfx_sample:
    push r30
    push r31
    lds r18,call_actor
    lsl r18
    ldi r30,lo8(.Lpoll_thresholds)
    ldi r31,hi8(.Lpoll_thresholds)
    add r30,r18
    adc r31,r1
    lpm r22,Z+
    lpm r23,Z
    pop r31
    pop r30
    sts call_pads,r1
    sts call_pads+1,r1
    sts call_pads+2,r1
    lds r18,call_samples
    lds r19,call_samples+1
    cp r18,r22
    cpc r19,r23
    brlo .Lsample
    ldi r18,16
    sts call_pads+1,r18
.Lsample:
    jmp __real_spy_gfx_sample
