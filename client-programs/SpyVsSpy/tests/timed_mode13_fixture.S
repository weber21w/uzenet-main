/* Reuse the explicit serial-pin fixture and counted output digests. Native
 * NMI instructions advance phase without becoming foreground work records.
 */
#define __wrap_spy_timed_service_instruction spy_world_trace_foreground
#include "timed_mode13_services_fixture.S"
#undef __wrap_spy_timed_service_instruction
.section .text.__wrap_spy_timed_service_instruction,"ax",@progbits
.global __wrap_spy_timed_service_instruction
__wrap_spy_timed_service_instruction:
    lds r18,SPY_TIMED_NMI_CONTEXT+2
    tst r18
    brne .Lworld_trace_nmi
    jmp spy_world_trace_foreground
.Lworld_trace_nmi:
    jmp __real_spy_timed_service_instruction
