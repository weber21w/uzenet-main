/* Player timers and dispatch. Foreground only; no peripheral/IRQ changes. */
#include "jnb_core_abi.h"
.section .text.JnbStepPlayerCore,"ax",@progbits
.global JnbStepPlayerCore
.type JnbStepPlayerCore,@function
JnbStepPlayerCore:
    push r28
    push r29
    movw r28,r24
    ldd r18,Y+JNB_CORE_STATE
    sbrc r18,2
    rjmp .Lstep_dead
    sbrs r18,7
    rjmp .Lstep_alive
    ldd r19,Y+JNB_CORE_RESPAWN
    tst r19
    breq .Lstep_clear_protection
    dec r19
    std Y+JNB_CORE_RESPAWN,r19
    brne .Lstep_alive
.Lstep_clear_protection:
    andi r18,127
    std Y+JNB_CORE_STATE,r18
.Lstep_alive:
 .irp reg,r12,r13,r14,r15,r16
    push \reg
 .endr
    ld r12,Y
    ldd r13,Y+1
    ldd r14,Y+2
    ldd r15,Y+3
 .rept 6
    asr r13
    ror r12
    asr r15
    ror r14
 .endr
    movw r24,r28
    movw r22,r12
    movw r20,r14
    call JnbPlayerHorizontal
    movw r24,r28
    movw r22,r12
    movw r20,r14
    call JnbPlayerJump
    mov r16,r24
    movw r24,r28
    call JnbMoveXCollide
    movw r24,r28
    call JnbMoveYCollide
    lsl r24
    lsl r24
    or r16,r24
    movw r24,r28
    call JnbPlayerContacts
    movw r24,r28
    call JnbTickAnimation
    mov r24,r16
 .irp reg,r16,r15,r14,r13,r12
    pop \reg
 .endr
    rjmp .Lstep_return
.Lstep_dead:
    call JnbTickAnimation
    ldd r18,Y+JNB_CORE_RESPAWN
    tst r18
    breq .Lstep_respawn
    dec r18
    std Y+JNB_CORE_RESPAWN,r18
    breq .Lstep_respawn
    clr r24
    rjmp .Lstep_return
.Lstep_respawn:
    ldi r24,16
.Lstep_return:
    pop r29
    pop r28
    ret
.size JnbStepPlayerCore,.-JnbStepPlayerCore
