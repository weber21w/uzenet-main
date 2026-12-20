/* Reuse the unchanged bus wrappers; replace only pending-clock accounting. */
#define __wrap_spy_source_clock_advance spy_fast_unused_legacy_advance
#include "source_phase_bridge.S"
#undef __wrap_spy_source_clock_advance
.section .text.__wrap_spy_source_clock_advance,"ax",@progbits
.global __wrap_spy_source_clock_advance
__wrap_spy_source_clock_advance:
    add r22,r13
    adc r23,r1
    clr r13
    call __real_spy_source_clock_advance
    lds r20,SPY_PHASE_OPERATION
    lds r18,SPY_PHASE_VALUE
    jmp spy_source_phase_advance
