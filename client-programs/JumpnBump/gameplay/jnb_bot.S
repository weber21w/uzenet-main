/* Deterministic bot helpers and tactical policy; foreground only, AVR-GCC ABI. */
#include "jnb_core_abi.h"
#include <avr/io.h>
.macro BOT_PIXEL lo,hi
 .rept 6
    asr \hi
    ror \lo
 .endr
.endm
.macro BOT_ABS lo,hi
    sbrs \hi,7
    rjmp 1f
    com \hi
    neg \lo
    sbci \hi,255
1:
.endm
.section .text.JnbBotRandom,"ax",@progbits
.global JnbBotRandom
.type JnbBotRandom,@function
JnbBotRandom:
    lds r18,jnb_bot_seed
    lds r19,jnb_bot_seed+1
    ldi r20,85
    mul r18,r20
    movw r24,r0
    mul r19,r20
    add r25,r0
    ldi r20,98
    mul r18,r20
    add r25,r0
    clr r1
    subi r24,lo8(-13849)
    sbci r25,hi8(-13849)
    sts jnb_bot_seed,r24
    sts jnb_bot_seed+1,r25
    mov r24,r25
    ret
.size JnbBotRandom,.-JnbBotRandom

.section .text.JnbBotHold,"ax",@progbits
.global JnbBotHold
.type JnbBotHold,@function
JnbBotHold:                 /* p=24, enabled=22, hold=20, roam=18 */
    movw r30,r24
    movw r26,r20
    tst r22
    breq .Lbot_disabled
    ldd r23,Z+JNB_CORE_STATE
    sbrc r23,2
    rjmp .Lbot_disabled
    /* Sequential scratch X pointers keep the caller's Y off the stack. */
    movw r26,r18
    ld r24,X
    mov r25,r24
    andi r25,127
    breq .Lbot_held
    dec r24
    st X,r24
.Lbot_held:
    movw r26,r20
    ld r24,X
    tst r24
    breq .Lbot_decide
    dec r24
    st X,r24
    ldd r24,Z+8
    sbrs r24,4
    rjmp .Lbot_no_decision
    sbrc r23,5
    rjmp .Lbot_no_decision
#if JNB_BOT_NAV
    /* Water jumps also need a released input before another stroke. */
    andi r23,10
    breq .Lbot_no_decision
#else
    sbrs r23,3
    rjmp .Lbot_no_decision
#endif
    andi r24,239
    std Z+8,r24
.Lbot_no_decision:
    clr r24
    rjmp .Lbot_hold_return
.Lbot_decide:
    ldi r24,1
.Lbot_hold_return:
    ret
.Lbot_disabled:
    std Z+8,r1
    st X,r1
    clr r24
    ret
.size JnbBotHold,.-JnbBotHold

.section .text.JnbBotInput,"ax",@progbits
.global JnbBotInput
.type JnbBotInput,@function
JnbBotInput:               /* Valid slot 0..3 in r24. The complete bot driver. */
    push r16
    push r28
    push r29
    mov r16,r24
    ldi r18,JNB_CORE_PLAYER_SIZE
    mul r24,r18
    /* Valid slots 0..3 keep MUL's high byte/r1 zero in both player layouts. */
    movw r28,r0
    subi r28,lo8(-(player))
    sbci r29,hi8(-(player))
    lds r22,bot_enabled
    sbrs r16,1
    rjmp .Linput_mask_low
    lsr r22
    lsr r22
.Linput_mask_low:
    sbrc r16,0
    lsr r22
    andi r22,1           /* Hold only needs a zero/nonzero enabled flag. */
    ldi r20,lo8(jnb_bot_hold)
    ldi r21,hi8(jnb_bot_hold)
    add r20,r16
    adc r21,r1
    ldi r18,lo8(jnb_bot_roam)
    ldi r19,hi8(jnb_bot_roam)
    add r18,r16
    adc r19,r1
    movw r24,r28
    rcall JnbBotHold
    tst r24
    breq .Linput_return
    mov r24,r16
    rcall JnbBotDecide
    std Y+8,r24
    rcall JnbBotRandom
    andi r24,7
    subi r24,lo8(-4)
    ldi ZL,lo8(jnb_bot_hold)
    ldi ZH,hi8(jnb_bot_hold)
    add ZL,r16
    adc ZH,r1
    st Z,r24
.Linput_return:
    pop r29
    pop r28
    pop r16
    ret
.size JnbBotInput,.-JnbBotInput

.section .text.JnbBotTarget,"ax",@progbits
.global JnbBotTarget
.type JnbBotTarget,@function
JnbBotTarget:              /* players=24, idx=22, enabled=20, teams=18, out=16 */
 .irp reg,r12,r13,r14,r15,r16,r17,r28,r29
    push \reg
 .endr
    movw r28,r24
    movw r30,r24
    mov r12,r22
    mov r19,r20
    mov r13,r18
    mov r14,r18
    mov r18,r12
    tst r18
    breq .Lbot_actor_team
.Lbot_team_shift:
    lsr r14
    lsr r14
    dec r18
    brne .Lbot_team_shift
.Lbot_actor_team:
    mov r26,r14
    andi r26,3
    mov r14,r26
    ldi r26,JNB_CORE_PLAYER_SIZE
    mul r12,r26
    add r28,r0
    adc r29,r1
    clr r1
    ld r20,Y
    ldd r21,Y+1
    ldd r22,Y+2
    ldd r23,Y+3
    BOT_PIXEL r20,r21
    BOT_PIXEL r22,r23
    ldi r24,255
    ldi r25,255
    ldi r26,4
    mov r15,r26
    clr r18
.Lbot_target_loop:
    cp r18,r12
    brne .Lbot_target_other
    rjmp .Lbot_target_next
.Lbot_target_other:
    sbrs r19,0
    rjmp .Lbot_target_next
    ldd r26,Z+JNB_CORE_STATE
    sbrc r26,2
    rjmp .Lbot_target_next
    mov r26,r13
    andi r26,3
    cp r26,r14
    breq .Lbot_target_next
    ld r26,Z
    ldd r27,Z+1
    BOT_PIXEL r26,r27
    sub r26,r20
    sbc r27,r21
    BOT_ABS r26,r27
    movw r28,r26
    ldd r26,Z+2
    ldd r27,Z+3
    BOT_PIXEL r26,r27
    sub r26,r22
    sbc r27,r23
    BOT_ABS r26,r27
    add r26,r28
    adc r27,r29
    cp r26,r24
    cpc r27,r25
    brsh .Lbot_target_next
    movw r24,r26
    mov r15,r18
.Lbot_target_next:
    adiw r30,JNB_CORE_PLAYER_SIZE
    inc r18
    lsr r19
    lsr r13
    lsr r13
    cpi r18,4
    breq .Lbot_target_done
    rjmp .Lbot_target_loop
.Lbot_target_done:
    movw r30,r16
    st Z,r24
    std Z+1,r25
    mov r24,r15
 .irp reg,r29,r28,r17,r16,r15,r14,r13,r12
    pop \reg
 .endr
    ret
.size JnbBotTarget,.-JnbBotTarget

.macro BOT_SET reg,value
    ldi r18,\value
    mov \reg,r18
.endm
#if !JNB_BOT_NAV
.section .text.JnbBotDecide,"ax",@progbits
.global JnbBotDecide
.type JnbBotDecide,@function
JnbBotDecide:               /* idx=r24; persistent policy state stays in registers. */
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r17,r28,r29
    push \reg
 .endr
    push r1
    push r1                /* Two-byte target distance, no new static SRAM. */
    mov r2,r24
    ldi r18,JNB_CORE_PLAYER_SIZE
    mul r24,r18
    ldi YL,lo8(player)
    ldi YH,hi8(player)
    add YL,r0
    adc YH,r1
    clr r1
    ld r4,Y
    ldd r5,Y+1
    ldd r6,Y+2
    ldd r7,Y+3
    BOT_PIXEL r4,r5
    BOT_PIXEL r6,r7
    BOT_SET r8,lo8(jnb_bot_roam)
    BOT_SET r9,hi8(jnb_bot_roam)
    add r8,r2
    adc r9,r1
    BOT_SET r10,lo8(jnb_bot_dist)
    BOT_SET r11,hi8(jnb_bot_dist)
    add r10,r2
    adc r11,r1
    in r16,_SFR_IO_ADDR(SPL)
    in r17,_SFR_IO_ADDR(SPH)
    subi r16,lo8(-1)
    sbci r17,hi8(-1)
    ldi r24,lo8(player)
    ldi r25,hi8(player)
    mov r22,r2
    lds r20,player_enabled
    lds r18,teams
    call JnbBotTarget
    mov r3,r24
    movw r30,r16
    ld r12,Z
    ldd r13,Z+1
    movw r24,r12
    cpi r24,lo8(1021)
    ldi r18,hi8(1021)
    cpc r25,r18
    brlo .Lpolicy_distance_small
    ldi r16,255
    rjmp .Lpolicy_distance_ready
.Lpolicy_distance_small:
    lsr r25
    ror r24
    lsr r25
    ror r24
    mov r16,r24
.Lpolicy_distance_ready:
    movw r30,r8
    ld r24,Z
    andi r24,127
    breq .Lpolicy_watchdog
    rjmp .Lpolicy_store_distance
.Lpolicy_watchdog:
    mov r24,r3
    cpi r24,4
    breq .Lpolicy_far
    ldi r18,161
    cp r12,r18
    cpc r13,r1
    brlo .Lpolicy_progress
.Lpolicy_far:
    BOT_SET r2,30
    rjmp .Lpolicy_new_roam
.Lpolicy_progress:
    mov r24,r16
    subi r24,lo8(-2)
    movw r30,r10
    ld r25,Z
    cp r24,r25
    brlo .Lpolicy_store_distance
    call JnbBotRandom
    andi r24,15
    brne .Lpolicy_store_distance
    BOT_SET r2,24
.Lpolicy_new_roam:
    call JnbBotRandom       /* Original left operand: direction, then duration. */
    andi r24,128
    mov r3,r24
    call JnbBotRandom
    andi r24,31
    add r24,r2
    or r24,r3
    movw r30,r8
    st Z,r24
.Lpolicy_store_distance:
    movw r30,r10
    st Z,r16
    movw r30,r8
    ld r24,Z
    mov r25,r24
    andi r25,127
    breq .Lpolicy_chase
    ldi r18,128
    sbrc r24,7
    ldi r18,64
    mov r14,r18
    clr r15
    call JnbBotRandom
    andi r24,7
    brne .Lpolicy_roam_jump_ready
    BOT_SET r15,1
.Lpolicy_roam_jump_ready:
    rjmp .Lpolicy_obstacles
.Lpolicy_chase:
    ldi r18,JNB_CORE_PLAYER_SIZE
    mul r3,r18
    ldi ZL,lo8(player)
    ldi ZH,hi8(player)
    add ZL,r0
    adc ZH,r1
    clr r1
    ld r12,Z
    ldd r13,Z+1
    BOT_PIXEL r12,r13
    ldd r24,Z+4
    ldd r25,Z+5
 .rept 4
    asr r25
    ror r24
 .endr
    add r12,r24
    adc r13,r25
    ldd r16,Z+2
    ldd r17,Z+3
    BOT_PIXEL r16,r17
    call JnbBotRandom
    andi r24,15
    subi r24,8
    clr r25
    sbrc r24,7
    com r25
    add r12,r24
    adc r13,r25
    sub r12,r4
    sbc r13,r5          /* Signed dx, including the original sampled lead. */
    BOT_SET r14,64
    cp r1,r12
    cpc r1,r13
    brge .Lpolicy_direction_ready
    BOT_SET r14,128
.Lpolicy_direction_ready:
    clr r15
    movw r24,r6
    sub r24,r16
    sbc r25,r17          /* dy=actor Y-target Y; positive means target above. */
    cp r1,r24
    cpc r1,r25
    brge .Lpolicy_no_evade
    cpi r24,32
    cpc r25,r1
    brge .Lpolicy_no_evade
    ldi r18,lo8(-31)
    cp r12,r18
    ldi r18,hi8(-31)
    cpc r13,r18
    brlt .Lpolicy_no_evade
    ldi r18,40
    cp r12,r18
    cpc r13,r1
    brge .Lpolicy_no_evade
    mov r18,r14
    ldi r19,192
    eor r18,r19
    mov r14,r18
    rjmp .Lpolicy_obstacles
.Lpolicy_no_evade:
    ldi r18,lo8(-3)
    cp r12,r18
    ldi r18,hi8(-3)
    cpc r13,r18
    brlt .Lpolicy_aim_jump
    ldi r18,12
    cp r12,r18
    cpc r13,r1
    brge .Lpolicy_aim_jump
    clr r14
.Lpolicy_aim_jump:
    cp r24,r1
    cpc r25,r1
    brlt .Lpolicy_obstacles
    BOT_SET r15,1
.Lpolicy_obstacles:
    movw r12,r4
    sbrs r14,6
    rjmp .Lpolicy_ahead_right
    ldi r18,8
    sub r12,r18
    sbc r13,r1
.Lpolicy_ahead_right:
    sbrs r14,7
    rjmp .Lpolicy_head
    ldi r18,16
    add r12,r18
    adc r13,r1
.Lpolicy_head:
    movw r24,r4
    movw r22,r6
    subi r22,8
    sbci r23,0
    call JnbBanAtPixel
    tst r24
    breq .Lpolicy_wall
    cpi r24,2
    breq .Lpolicy_wall
    clr r15
    rjmp .Lpolicy_result
.Lpolicy_wall:
    movw r24,r12
    movw r22,r6
    call JnbBanAtPixel
    tst r24
    breq .Lpolicy_held_jump
    cpi r24,2
    breq .Lpolicy_held_jump
    ldi r18,17
    cp r4,r18
    cpc r5,r1
    brlt .Lpolicy_held_jump
    ldi r18,lo8(328)
    cp r4,r18
    ldi r18,hi8(328)
    cpc r5,r18
    brge .Lpolicy_held_jump
    BOT_SET r15,1
    rjmp .Lpolicy_result
.Lpolicy_held_jump:
    ldd r18,Y+8
    sbrs r18,4
    rjmp .Lpolicy_result
    movw r24,r12
    movw r22,r6
    subi r22,lo8(-8)
    sbci r23,hi8(-8)
    call JnbBanAtPixel
    tst r24
    breq .Lpolicy_result
    cpi r24,2
    breq .Lpolicy_result
    BOT_SET r15,1
.Lpolicy_result:
    mov r24,r14
    tst r15
    breq .Lpolicy_return
    ori r24,16
.Lpolicy_return:
    pop r0
    pop r0
 .irp reg,r29,r28,r17,r16,r15,r14,r13,r12,r11,r10,r9,r8,r7,r6,r5,r4,r3,r2
    pop \reg
 .endr
    ret
.size JnbBotDecide,.-JnbBotDecide
#endif
