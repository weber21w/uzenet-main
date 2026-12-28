/* Ordered player updates and effects. AVR-GCC ABI; foreground only. */
#include "jnb_core_abi.h"
.section .text.JnbDispatchPlayerEvents,"ax",@progbits
.global JnbDispatchPlayerEvents
.type JnbDispatchPlayerEvents,@function
JnbDispatchPlayerEvents:     /* idx=24, events=22, spawn=20, sound=18 */
 .irp reg,r14,r15,r16,r17
    push \reg
 .endr
    mov r16,r24
    mov r17,r22
    movw r14,r18
    sbrs r17,4
    rjmp .Levent_jump0
    movw r30,r20
    icall
.Levent_jump0:
    sbrs r17,0
    rjmp .Levent_jump1
    ldi r24,0
    mov r22,r16
    movw r30,r14
    icall
.Levent_jump1:
    sbrs r17,1
    rjmp .Levent_spring
    ldi r24,0
    mov r22,r16
    movw r30,r14
    icall
.Levent_spring:
    sbrs r17,2
    rjmp .Levent_splash
    sts jnb_spring_frame,r1
    ldi r24,3
    sts jnb_spring_tick,r24
    mov r22,r16
    movw r30,r14
    icall
.Levent_splash:
    sbrs r17,3
    rjmp .Levent_return
    ldi r24,4
    mov r22,r16
    movw r30,r14
    icall
.Levent_return:
 .irp reg,r17,r16,r15,r14
    pop \reg
 .endr
    ret
.size JnbDispatchPlayerEvents,.-JnbDispatchPlayerEvents

.section .text.JnbStepPlayers,"ax",@progbits
.global JnbStepPlayers
.type JnbStepPlayers,@function
JnbStepPlayers:            /* enabled=24, spawn=22, sound=20 */
 .irp reg,r12,r13,r14,r15,r16,r17,r28,r29
    push \reg
 .endr
    mov r17,r24
    movw r12,r22
    movw r14,r20
    clr r16
    ldi YL,lo8(player)
    ldi YH,hi8(player)
.Lplayers_loop:
    sbrs r17,0
    rjmp .Lplayers_next
    movw r24,r28
    call JnbStepPlayerCore
    tst r24
    breq .Lplayers_next
    mov r22,r24
    mov r24,r16
    movw r20,r12
    movw r18,r14
    call JnbDispatchPlayerEvents
.Lplayers_next:
    adiw YL,JNB_CORE_PLAYER_SIZE
    lsr r17
    inc r16
    cpi r16,4
    brlo .Lplayers_loop
 .irp reg,r29,r28,r17,r16,r15,r14,r13,r12
    pop \reg
 .endr
    ret
.size JnbStepPlayers,.-JnbStepPlayers

.section .text.JnbUpdateSpring,"ax",@progbits
.global JnbUpdateSpring
.type JnbUpdateSpring,@function
JnbUpdateSpring:
    lds r24,jnb_spring_frame
    cpi r24,5
    brsh .Lspring_return
    lds r25,jnb_spring_tick
    dec r25
    sts jnb_spring_tick,r25
    brne .Lspring_return
    inc r24
    sts jnb_spring_frame,r24
    ldi r25,3
    sts jnb_spring_tick,r25
.Lspring_return:
    ret
.size JnbUpdateSpring,.-JnbUpdateSpring
