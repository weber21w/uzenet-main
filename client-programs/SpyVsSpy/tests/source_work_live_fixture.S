/* Continuous native work -> production event binding -> timed native NMI.
 * The fixture supplies eligible deadlines, never NMI bus times/durations.
 */
#include "source_nmi_fixture.S"
.section .bss
.global live_work_target,live_work_a,live_work_events
live_work_target: .skip 2
live_work_a: .skip 1
live_work_events: .skip 1
.section .text.test_source_work_live,"ax",@progbits
.global test_source_work_live
test_source_work_live:
    SENTER
    lds r30,live_work_target
    lds r31,live_work_target+1
    lds r20,live_work_a
    movw r24,r14
    icall
    SLEAVE
.section .text.__wrap_spy_source_clock_event,"ax",@progbits
.global __wrap_spy_source_clock_event
__wrap_spy_source_clock_event:
    lds r18,live_work_events
    inc r18
    sts live_work_events,r18
    jmp __real_spy_source_clock_event
