#include <avr/io.h>
#ifndef GAUNTLET_LOCAL_PREVIEW
#define GAUNTLET_LOCAL_PREVIEW (!GAUNTLET_TAS_COMPAT)
#endif
#if GAUNTLET_LOCAL_PREVIEW && !GAUNTLET_C_REFERENCE
.section .text.PreviewLocal,"ax",@progbits
.global PreviewLocal
.type PreviewLocal,@function
PreviewLocal:
    lds r18,link_state
    cpi r18,3
    breq 1f
    ret
1:  lds r18,monster_paused
    lds r19,player_transition
    or r18,r19
    lds r19,player_exit
    or r18,r19
    lds r19,player_teleport
    or r18,r19
    lds r19,player_attack
    or r18,r19
    brne .Lpreview_ret
    lds r18,player_health
    lds r19,player_health+1
    or r18,r19
    breq .Lpreview_ret
    lds r18,player_effects
    sbrc r18,6
    ret
    movw r30,r24
    ldd r18,Z+4
    cpi r18,255
    breq .Lpreview_ret
    push r28
    push r29
    movw r28,r24
    call GetVsyncCounter
    lds r18,preview_confirm
    lds r19,preview_confirm+1
    sub r24,r18
    sbc r25,r19
    sbiw r24,8
    brsh .Lpreview_done
    lds r18,preview_pad
    lds r19,input_latched
    tst r19
    breq 2f
    lds r22,local_input
    lds r23,local_input+1
    or r18,r22
2:  andi r18,12
    brne .Lpreview_done
    tst r19
    breq 3f
    movw r24,r28
    call PreviewStep
3:  lds r22,preview_pad
    lds r23,preview_pad+1
    movw r24,r28
    call PreviewStep
.Lpreview_done:
    pop r29
    pop r28
.Lpreview_ret:
    ret
.size PreviewLocal,.-PreviewLocal

.section .text.PreviewStep,"ax",@progbits
.global PreviewStep
.type PreviewStep,@function
PreviewStep:
    andi r23,3
    brne .Lpreview_step_ret
    sbrc r22,0
    ret
    clr r18
    clr r19
    sbrc r22,7
    inc r18
    sbrc r22,6
    dec r18
    sbrc r22,5
    inc r19
    sbrc r22,4
    dec r19
    mov r20,r18
    or r20,r19
    brne 1f
.Lpreview_step_ret:
    ret
1:  clr r26
    clr r27
    ldi r30,lo8(pm(.Lpreview_step_start))
    ldi r31,hi8(pm(.Lpreview_step_start))
    jmp __prologue_saves__+20
.Lpreview_step_start:
    movw r28,r24
    mov r16,r18
    mov r17,r19
    mov r24,r16
    mov r22,r17
    call Facing
    mov r15,r24
    ldi r30,lo8(hero_speed)
    ldi r31,hi8(hero_speed)
    tst r16
    breq 1f
    tst r17
    breq 1f
    ldi r30,lo8(hero_diagonal)
    ldi r31,hi8(hero_diagonal)
1:  lds r18,player_upgrades
    andi r18,4
    lds r19,player_class
    add r18,r19
    add r30,r18
    adc r31,r1
    lpm r12,Z
    clr r13
.Lpreview_axis:
    mov r18,r16
    cpse r13,r1
    mov r18,r17
    tst r18
    breq .Lpreview_next_axis
    mov r14,r12
.Lpreview_probe:
    rcall .Lpreview_endpoint
    call PreviewObstruction
    or r24,r25
    breq .Lpreview_move
    dec r14
    brne .Lpreview_probe
    rjmp .Lpreview_next_axis
.Lpreview_move:
    rcall .Lpreview_endpoint
    andi r25,1
    st Y,r24
    std Y+1,r25
    std Y+2,r22
    std Y+3,r23
    ldi r18,128
    or r15,r18
.Lpreview_next_axis:
    inc r13
    mov r18,r13
    cpi r18,2
    brlo .Lpreview_axis
    clr r24
    sbrs r15,7
    rjmp .Lpreview_pose
    call GetVsyncCounter
    andi r24,4
    lsl r24
.Lpreview_pose:
    mov r18,r15
    andi r18,7
    or r24,r18
    std Y+4,r24
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    ldi r30,8
    jmp __epilogue_restores__+20
.Lpreview_endpoint:
    ld r24,Y
    ldd r25,Y+1
    ldd r22,Y+2
    ldd r23,Y+3
    mov r18,r14
    tst r13
    brne .Lpreview_endpoint_y
    muls r16,r18
    add r24,r0
    adc r25,r1
    clr r1
    ret
.Lpreview_endpoint_y:
    muls r17,r18
    add r22,r0
    adc r23,r1
    clr r1
    ret
.size PreviewStep,.-PreviewStep
#endif
