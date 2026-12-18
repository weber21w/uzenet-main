/* Original individual countdown steps $835F/$83B3, native AVR.
 * r25:r24=loaded source ZP; r24=status. Preserve r2-r17/Y/r1=0.
 * Source byte wrapping, subtraction-N and digit write order are retained.
 * These entries do not reset $0C or submit the HUD as enclosing $8341 does.
 */
#include "source_abi.h"
#include "state_access.h"
SPUBLIC spy_clock_step_lower_835f,.Llower
SPUBLIC spy_clock_step_upper_83b3,.Lupper

.section .text.spy_timer_steps,"ax",@progbits
.Llower:
    ldi r16,32
    rjmp .Lstep
.Lupper:
    clr r16
.Lstep:
    movw r28,r14
    add r28,r16
    adc r29,r1
    ldd r24,Y+0x1d
    sbrc r24,2
    rjmp .Lok
    SPY_STATE_PTR r26,r27,0x400
    tst r16
    breq .Lclock_ready
    adiw r26,6
.Lclock_ready:
    call .Ldecrement
    sbrc r24,2
    std Y+0x1d,r24
.Lok:
    clr r24
    ret
.Ldecrement:
    adiw r26,4
    ld r18,X
    dec r18
    st X,r18
    cpi r18,0x30
    brpl .Lreturn
    ldi r18,0x39
    st X,r18
    sbiw r26,1
    ld r18,X
    dec r18
    st X,r18
    cpi r18,0x30
    brpl .Lreturn
    ldi r18,0x35
    st X,r18
    sbiw r26,2
    ld r18,X
    dec r18
    st X,r18
    cpi r18,0x30
    brpl .Lreturn
    ldi r18,0x39
    st X,r18
    sbiw r26,1
    ld r18,X
    dec r18
    st X,r18
    cpi r18,0x30
    brpl .Lreturn
    ldi r18,0x30
    adiw r26,4
    st X,r18
    sbiw r26,1
    st X,r18
    sbiw r26,2
    st X,r18
    sbiw r26,1
    st X,r18
    ori r24,4
.Lreturn:
    ret
