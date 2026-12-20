/* Work timing with phase-derived source NMI recognition. No supplied deadline.
 * Existing post-instruction ABI: PCr23:r22, cyclesr20, Ar24; live ZPr15:r14.
 * Caller owns SPI. Updates are checked at instruction returns; native NMI bus
 * writes/reads also advance the same phase through source_phase_bridge.S.
 * Complete foreground work coverage, startup alignment and hardware cadence
 * remain integration work. NMI body is non-reentrant; nested source handler
 * recognition inside the generated body is not qualified by this module.
 */
#include "source_clock.h"
#include "source_phase.h"
.section .text.spy_work_instruction,"ax",@progbits
.global spy_work_instruction
spy_work_instruction:
    push r30
    push r31
    sts SPY_SOURCE_CLOCK_CONTEXT+SPY_SOURCE_CLOCK_PC,r22
    sts SPY_SOURCE_CLOCK_CONTEXT+SPY_SOURCE_CLOCK_PC+1,r23
    mov r22,r20
    clr r23
    call spy_source_clock_advance
    tst r24
    brne .Lphase_work_return
.Lphase_work_poll:
    lds r18,SPY_SOURCE_PHASE_CONTEXT+SPY_PHASE_PREV_NEED
    tst r18
    breq .Lphase_work_good
    call spy_source_phase_accept
    tst r24
    brne .Lphase_work_return
    movw r24,r14
    call spy_timed_nmi_apply_8066
    tst r24
    breq .Lphase_work_poll
.Lphase_work_return:
    pop r31
    pop r30
    ret
.Lphase_work_good:
    clr r24
    rjmp .Lphase_work_return
