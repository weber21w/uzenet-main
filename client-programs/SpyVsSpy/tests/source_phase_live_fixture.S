/* Phase-derived continuous work; all source I/O times are OUTPUT traces. */
#include "source_nmi_fixture.S"
#include "../src/source_phase.h"
.section .bss
.global spy_source_phase_context,spy_phase_operation,spy_phase_value
.global phase_live_target,phase_live_a,phase_live_events
spy_source_phase_context: .skip SPY_SOURCE_PHASE_BYTES
spy_phase_operation: .skip 1
spy_phase_value: .skip 1
phase_live_target: .skip 2
phase_live_a: .skip 1
phase_live_events: .skip 2
.section .text.test_phase_work,"ax",@progbits
.global test_phase_work
test_phase_work:
    SENTER
    lds r30,phase_live_target
    lds r31,phase_live_target+1
    lds r20,phase_live_a
    movw r24,r14
    icall
    SLEAVE
.section .text.__wrap_spy_timed_nmi_apply_8066,"ax",@progbits
.global __wrap_spy_timed_nmi_apply_8066
__wrap_spy_timed_nmi_apply_8066:
    lds r18,phase_live_events
    lds r19,phase_live_events+1
    subi r18,lo8(-1)
    sbci r19,hi8(-1)
    sts phase_live_events,r18
    sts phase_live_events+1,r19
    jmp __real_spy_timed_nmi_apply_8066
