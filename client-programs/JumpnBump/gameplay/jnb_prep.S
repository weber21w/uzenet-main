/* Frame admission and idle UART pumping, replacing the C wait coordinator.
 * Frame/field constants are checked in the game C translation unit. The line
 * estimator is exactly the existing unsigned-byte formula. No saved regs,
 * private SRAM, IRQ masking or reduced rendering/network/audio work.
 */
#include "jnb_prep.h"
#if JNB_USE_ASM_PREP
#if JNB_STRICT_PREP
#define PREP_MIN JNB_PREP_ADMIT_LINES
#define PUMP_MIN 24
#else
#define PREP_MIN 50
#define PUMP_MIN 16
#endif
.section .text.JnbPrepLinesLeft,"ax",@progbits
.global JnbPrepLinesLeft
.type JnbPrepLinesLeft,@function
JnbPrepLinesLeft:
    lds r24,sync_pulse
    lds r18,first_render_line
    ldi r19,252
    sub r19,r18
    lds r18,sync_phase
    tst r18
    brne .Lprep_hsync
    ldi r24,253
    sub r24,r19
    ret
.Lprep_hsync:
    cp r19,r24
    brsh .Lprep_after
    sub r24,r19
    ret
.Lprep_after:
    subi r19,168
    cp r19,r24
    brlo .Lprep_active
    /* sp + 9 + 253 - first == sp + 94 - (first - 168), mod 256. */
    sub r24,r19
    subi r24,lo8(-94)
    ret
.Lprep_active:
    clr r24
    ret
.size JnbPrepLinesLeft,.-JnbPrepLinesLeft
.section .text.JnbWaitFreshVsync,"ax",@progbits
.global JnbWaitFreshVsync,JnbAssemblyPrep
.set JnbAssemblyPrep,1
.type JnbWaitFreshVsync,@function
JnbWaitFreshVsync:
    lds r24,jnb_un_stage
    cpi r24,3
    brne .Lprep_wait
    call GetVsyncFlag
    tst r24
    breq .Lprep_wait
    call JnbPrepLinesLeft
    cpi r24,PREP_MIN
    brlo .Lprep_wait
    jmp ClearVsyncFlag
.Lprep_wait:
    call ClearVsyncFlag
.Lprep_poll:
    call GetVsyncFlag
    tst r24
    brne .Lprep_boundary
    call JnbPrepLinesLeft
    cpi r24,PUMP_MIN
    brlo .Lprep_poll
#if JNB_STRICT_PREP
    /* The fresh boundary is imminent here. Leave that interval for the
     * renderer rather than starting another scratch-preserving network pump. */
    cpi r24,92
    brsh .Lprep_poll
    call GetVsyncFlag
    tst r24
    brne .Lprep_boundary
#endif
    clr r24
    call ReadJoypad
    call JnbUzeNet_Pump
    rjmp .Lprep_poll
.Lprep_boundary:
#if JNB_STRICT_PREP
    lds r24,jnb_un_stage
    cpi r24,3
    brne .Lprep_done
    call JnbPrepLinesLeft
    cpi r24,PREP_MIN
    brlo .Lprep_wait
.Lprep_done:
#endif
    jmp ClearVsyncFlag
.size JnbWaitFreshVsync,.-JnbWaitFreshVsync
#endif
