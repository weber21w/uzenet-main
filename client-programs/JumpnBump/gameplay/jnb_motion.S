/* Horizontal input and position integration, AVR-GCC ABI. No interrupt or
 * peripheral changes. r1 stays zero; all callee-saved registers are preserved. */
#include "jnb_core_abi.h"
.section .text.JnbPlayerHorizontal,"ax",@progbits
.global JnbPlayerHorizontal
.type JnbPlayerHorizontal,@function
JnbPlayerHorizontal:           /* p=r25:24, pixel x=r23:22, pixel y=r21:20 */
 .irp reg,r10,r12,r13,r14,r15,r16,r17,r28,r29
    push \reg
 .endr
    movw r28,r24
    movw r12,r22
    movw r14,r20
    ldi r18,16
    add r14,r18
    adc r15,r1
    clr r16                  /* 0 = friction, 1 = right, 255 = left */
    ldd r18,Y+8
    andi r18,192
    breq .Lfeet
    ldi r16,1
    cpi r18,128
    breq .Lfeet
    cpi r18,64
    breq .Lleft_input
    ldd r18,Y+JNB_CORE_STATE
    sbrs r18,0               /* both held: retain facing direction */
    rjmp .Lfeet
.Lleft_input:
    ldi r16,255
.Lfeet:
    movw r24,r12
    movw r22,r14
    call JnbBanAtPixel
    mov r17,r24
    movw r24,r12
    adiw r24,8
    movw r22,r14
    call JnbBanAtPixel
    mov r10,r24
    movw r24,r12
    adiw r24,15
    movw r22,r14
    call JnbBanAtPixel         /* left=r17, middle=r10, right=r24 */
    ldd r18,Y+4
    ldd r19,Y+5
    tst r16
    brne .Ldirection
    rjmp .Lfriction
.Ldirection:
    movw r20,r18
    sbrs r16,7
    rjmp .Lsurface
    com r21
    neg r20
    sbci r21,255              /* signed 16-bit speed along direction */
.Lsurface:
    ldi r22,3
    cp r10,r22
    breq .Lcenter_ice
    cpi r17,1
    breq .Ledge_second
    cpi r24,3
    breq .Ledge_ice
.Ledge_second:
    cpi r17,3
    brne .Lnormal_ground
    cpi r24,1
    brne .Ledge_ice
.Lnormal_ground:
    ldi r22,12
    sbrc r21,7
    ldi r22,16
    rjmp .Laccelerate
.Ledge_ice:                   /* Original quirk: raw speed >0 both ways. */
    cp r1,r18
    cpc r1,r19
    brlt .Lone
    rjmp .Ldither
.Lcenter_ice:
    sbrc r21,7
    rjmp .Lone
.Ldither:
    lds r22,jnb_frame_counter
    andi r22,3
    breq .Laccelerate
.Lone:
    ldi r22,1
.Laccelerate:
    clr r23
    sbrc r16,7
    rjmp .Laccelerate_left
    add r18,r22
    adc r19,r23
    cpi r18,97
    cpc r19,r1
    brlt .Lright_state
    ldi r18,96
    clr r19
.Lright_state:
    ldd r24,Y+JNB_CORE_STATE
    andi r24,254
    rjmp .Laction_store
.Laccelerate_left:
    sub r18,r22
    sbc r19,r23
    cpi r18,lo8(-96)
    ldi r24,hi8(-96)
    cpc r19,r24
    brge .Lleft_state
    ldi r18,lo8(-96)
    ldi r19,hi8(-96)
.Lleft_state:
    ldd r24,Y+JNB_CORE_STATE
    ori r24,1
.Laction_store:
    std Y+JNB_CORE_STATE,r24
    std Y+4,r18
    std Y+5,r19
    ldd r24,Y+JNB_CORE_ANIM
    andi r24,7
    brne .Lmotion_done
    ldi r24,1
    std Y+JNB_CORE_ANIM,r24
    std Y+JNB_CORE_TICK,r1
    rjmp .Lmotion_done
.Lfriction:
    mov r23,r10
    cpi r23,1
    breq .Lfriction_apply
    cpi r23,4
    breq .Lfriction_apply
    cpi r24,3
    breq .Lfriction_second
    cpi r17,1
    breq .Lfriction_apply
    cpi r17,4
    breq .Lfriction_apply
.Lfriction_second:
    cpi r17,3
    breq .Lfriction_anim
    cpi r24,1
    breq .Lfriction_apply
    cpi r24,4
    brne .Lfriction_anim
.Lfriction_apply:
    sbrc r19,7
    rjmp .Lfriction_negative
    subi r18,16
    sbci r19,0
    brpl .Lfriction_store
    rjmp .Lstop
.Lfriction_negative:
    subi r18,lo8(-16)
    sbci r19,hi8(-16)
    brmi .Lfriction_store
.Lstop:
    clr r18
    clr r19
.Lfriction_store:
    std Y+4,r18
    std Y+5,r19
.Lfriction_anim:
    ldd r24,Y+JNB_CORE_ANIM
    andi r24,7
    cpi r24,1
    brne .Lmotion_done
    std Y+JNB_CORE_ANIM,r1
    std Y+JNB_CORE_TICK,r1
.Lmotion_done:
 .irp reg,r29,r28,r17,r16,r15,r14,r13,r12,r10
    pop \reg
 .endr
    ret
.size JnbPlayerHorizontal,.-JnbPlayerHorizontal

.section .text.JnbIntegrateX,"ax",@progbits
.global JnbIntegrateX
.type JnbIntegrateX,@function
JnbIntegrateX:
    movw r30,r24
    ld r18,Z
    ldd r19,Z+1
    ldd r20,Z+4
    ldd r21,Z+5
    add r18,r20
    adc r19,r21
    brmi .Lclamp_zero
    cpi r19,hi8(21568)
    brlo .Lposition_store
    brne .Lclamp_right
    cpi r18,lo8(21568)
    brlo .Lposition_store
.Lclamp_right:
    ldi r18,lo8(21504)
    ldi r19,hi8(21504)
    rjmp .Lposition_stop
.Lclamp_zero:
    clr r18
    clr r19
.Lposition_stop:
    std Z+4,r1
    std Z+5,r1
.Lposition_store:
    st Z,r18
    std Z+1,r19
    ret
.size JnbIntegrateX,.-JnbIntegrateX
