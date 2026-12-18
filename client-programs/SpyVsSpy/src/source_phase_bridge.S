/* Link wrapping for the phase-qualified source-clock/NMI variant.
 * Only $2000/$2001/$2002 affect this phase model. Other native PPU/device
 * effects stay in their existing adapters. No bus times or eligible deadlines
 * are supplied externally. Caller allocates two private operation bytes.
 */
#include "source_clock.h"
#include "source_phase.h"
#ifndef SPY_PHASE_OPERATION
#define SPY_PHASE_OPERATION spy_phase_operation
#endif
#ifndef SPY_PHASE_VALUE
#define SPY_PHASE_VALUE spy_phase_value
#endif
.section .text.__wrap_spy_source_clock_advance,"ax",@progbits
.global __wrap_spy_source_clock_advance
__wrap_spy_source_clock_advance:
    /* The original advance retains r23:r22; phase consumes that same delta. */
    call __real_spy_source_clock_advance
    lds r20,SPY_PHASE_OPERATION
    lds r18,SPY_PHASE_VALUE
    jmp spy_source_phase_advance
.section .text.__wrap_spy_timed_nmi_cpu_read,"ax",@progbits
.global __wrap_spy_timed_nmi_cpu_read
__wrap_spy_timed_nmi_cpu_read:
    sts SPY_PHASE_OPERATION,r1
    cpi r23,0x20
    brne .Lphase_cpu_read
    cpi r22,2
    brne .Lphase_cpu_read
    ldi r18,3
    sts SPY_PHASE_OPERATION,r18
.Lphase_cpu_read:
    call __real_spy_timed_nmi_cpu_read
    lds r18,SPY_PHASE_OPERATION
    cpi r18,3
    brne .Lphase_read_return
    /* NMI sites discard the read result; foreground polling can use vblank.
     * Sprite flags and PPU open bus are outside this phase-only result. */
    lds r24,SPY_SOURCE_PHASE_CONTEXT+SPY_PHASE_STATUS
.Lphase_read_return:
    sts SPY_PHASE_OPERATION,r1
    sts SPY_PHASE_VALUE,r1
    ret
.section .text.__wrap_spy_timed_nmi_cpu_write,"ax",@progbits
.global __wrap_spy_timed_nmi_cpu_write
__wrap_spy_timed_nmi_cpu_write:
    sts SPY_PHASE_OPERATION,r1
    sts SPY_PHASE_VALUE,r20
    cpi r23,0x20
    brne .Lphase_cpu_write
    cpi r22,2
    brsh .Lphase_cpu_write
    mov r18,r22
    inc r18
    sts SPY_PHASE_OPERATION,r18
.Lphase_cpu_write:
    call __real_spy_timed_nmi_cpu_write
    sts SPY_PHASE_OPERATION,r1
    sts SPY_PHASE_VALUE,r1
    ret
.section .text.__wrap_spy_timed_nmi_abort,"ax",@progbits
.global __wrap_spy_timed_nmi_abort
__wrap_spy_timed_nmi_abort:
    sts SPY_PHASE_OPERATION,r1
    sts SPY_PHASE_VALUE,r1
    jmp __real_spy_timed_nmi_abort
