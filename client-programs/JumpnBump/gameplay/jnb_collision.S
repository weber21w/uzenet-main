/* Pure pair response and stomp state, AVR-GCC ABI. Effects stay in C. */
#include "jnb_core_abi.h"
.macro NEG16 lo,hi
    com \hi
    neg \lo
    sbci \hi,255
.endm
.section .text.JnbStompState,"ax",@progbits
.global JnbStompState
.type JnbStompState,@function
JnbStompState:             /* killer=r25:24, victim=r23:22, index=r20 */
    push r28
    push r29
    movw r28,r24
    movw r30,r22
    ldd r18,Y+6
    ldd r19,Y+7
    /* The AVR C optimizer clamps incoming speeds <=255 before negation,
     * including INT16_MIN; keep that compiled reference behavior. */
    cpi r18,0
    ldi r21,1
    cpc r19,r21
    brge .Lstomp_reflect
    clr r18
    ldi r19,255
    rjmp .Lstomp_bounce
.Lstomp_reflect:
    NEG16 r18,r19
.Lstomp_bounce:
    std Y+6,r18
    std Y+7,r19
    ldd r18,Y+JNB_CORE_STATE
    ori r18,64
    std Y+JNB_CORE_STATE,r18
    ldd r18,Z+JNB_CORE_STATE
    sbrc r18,7
    rjmp .Lstomp_protected
    ori r18,4
    std Z+JNB_CORE_STATE,r18
    ldi r18,60
    std Z+JNB_CORE_RESPAWN,r18
    std Z+4,r1
    std Z+5,r1
    std Z+6,r1
    std Z+7,r1
    ldi r18,6
    std Z+JNB_CORE_ANIM,r18
    std Z+JNB_CORE_TICK,r1
    ldd r18,Y+JNB_CORE_SCORE
    cpi r18,255
    breq .Lstomp_history
    inc r18
    std Y+JNB_CORE_SCORE,r18
.Lstomp_history:
#if !JNB_AUDIO
    movw r26,r28
    adiw r26,JNB_CORE_BUMPED
    add r26,r20
    adc r27,r1
    ld r18,X
    cpi r18,255
    breq .Lstomp_scored
    inc r18
    st X,r18
.Lstomp_scored:
#endif
    ldi r24,1
    rjmp .Lstomp_done
.Lstomp_protected:
    clr r24
.Lstomp_done:
    pop r29
    pop r28
    ret
.size JnbStompState,.-JnbStompState

.section .text.JnbPairResponse,"ax",@progbits
.global JnbPairResponse
.type JnbPairResponse,@function
JnbPairResponse:              /* A=r25:24, B=r23:22 */
    push r28
    push r29
    movw r28,r24
    movw r30,r22
    ldd r18,Y+2
    ldd r19,Y+3
    ldd r20,Z+2
    ldd r21,Z+3
    sub r18,r20
    sbc r19,r21
    movw r20,r18
    sbrs r21,7
    rjmp .Lpair_height
    NEG16 r20,r21
.Lpair_height:
    /* abs(-32768) retains its signed wrap, as in the AVR C reference. */
    cpi r20,lo8(384)
    ldi r24,hi8(384)
    cpc r21,r24
    brlt .Lpair_side
    ldi r24,1
    sbrc r19,7
    rjmp .Lpair_top_ready
    movw r20,r28
    movw r28,r30
    movw r30,r20
    ldi r24,2
.Lpair_top_ready:
    ldd r18,Y+7
    sbrs r18,7
    rjmp .Lpair_done
    ldd r18,Z+7
    sbrs r18,7
    rjmp .Lpair_none
    std Z+6,r1
    std Z+7,r1
    rjmp .Lpair_none
.Lpair_side:
    ld r18,Y
    ldd r19,Y+1
    ld r20,Z
    ldd r21,Z+1
    ldi r25,0
    cp r18,r20
    cpc r19,r21
    brge .Lpair_ordered
    ldi r25,1              /* A is left. Equality follows original B-left. */
.Lpair_ordered:
    ldd r22,Y+4
    ldd r23,Y+5
    ldd r26,Z+4
    ldd r27,Z+5
    cp r1,r22
    cpc r1,r23
    brlt .Lpair_a_forward
    sbrc r27,7
    rjmp .Lpair_b_backward
    sub r18,r22
    sbc r19,r23
    st Y,r18
    std Y+1,r19
    sub r20,r26
    sbc r21,r27
    st Z,r20
    std Z+1,r21
    rjmp .Lpair_velocity
.Lpair_a_forward:
    tst r25
    breq .Lpair_place_b_left
    subi r20,lo8(768)
    sbci r21,hi8(768)
    st Y,r20
    std Y+1,r21
    rjmp .Lpair_velocity
.Lpair_place_b_left:
    subi r18,lo8(768)
    sbci r19,hi8(768)
    st Z,r18
    std Z+1,r19
    rjmp .Lpair_velocity
.Lpair_b_backward:
    tst r25
    breq .Lpair_place_a_right
    subi r18,lo8(-768)
    sbci r19,hi8(-768)
    st Z,r18
    std Z+1,r19
    rjmp .Lpair_velocity
.Lpair_place_a_right:
    subi r20,lo8(-768)
    sbci r21,hi8(-768)
    st Y,r20
    std Y+1,r21
.Lpair_velocity:
    tst r25
    breq .Lpair_b_left
    cp r1,r26
    cpc r1,r27
    brge .Lpair_right_b
    NEG16 r26,r27
.Lpair_right_b:
    sbrs r23,7
    rjmp .Lpair_store_velocity
    NEG16 r22,r23
    rjmp .Lpair_store_velocity
.Lpair_b_left:
    sbrs r27,7
    rjmp .Lpair_left_b
    NEG16 r26,r27
.Lpair_left_b:
    cp r1,r22
    cpc r1,r23
    brge .Lpair_store_velocity
    NEG16 r22,r23
.Lpair_store_velocity:
    std Y+4,r26
    std Y+5,r27
    std Z+4,r22
    std Z+5,r23
.Lpair_none:
    clr r24
.Lpair_done:
    pop r29
    pop r28
    ret
.size JnbPairResponse,.-JnbPairResponse

.section .text.JnbResolvePlayers,"ax",@progbits
.global JnbResolvePlayers
.type JnbResolvePlayers,@function
JnbResolvePlayers:          /* players=24, enabled=22, teams=20, kill=19:18 */
 .irp reg,r2,r3,r4,r5,r6,r7,r8,r9,r10,r11,r12,r13,r14,r15,r16,r28,r29
    push \reg
 .endr
    movw r2,r24
    movw r28,r24
    mov r6,r22
    mov r7,r20
    movw r14,r18
    clr r10
    ldi r18,1
    mov r12,r18
.Lresolve_a:
    mov r18,r6
    and r18,r12
    brne .Lresolve_a_enabled
    rjmp .Lresolve_next_a
.Lresolve_a_enabled:
    ldd r18,Y+JNB_CORE_STATE
    sbrc r18,2
    rjmp .Lresolve_next_a
    mov r18,r7
    andi r18,3
    mov r8,r18
    mov r9,r7
    lsr r9
    lsr r9
    mov r11,r10
    inc r11
    mov r13,r12
    lsl r13
    movw r26,r28
    adiw r26,JNB_CORE_PLAYER_SIZE
    movw r4,r26
.Lresolve_b:
    ldi r18,4
    cp r11,r18
    brlo .Lresolve_b_valid
    rjmp .Lresolve_next_a
.Lresolve_b_valid:
    mov r18,r6
    and r18,r13
    brne .Lresolve_b_enabled
    rjmp .Lresolve_next_b
.Lresolve_b_enabled:
    movw r30,r4
    ldd r18,Z+JNB_CORE_STATE
    sbrc r18,2
    rjmp .Lresolve_next_b
    mov r18,r9
    andi r18,3
    cp r18,r8
    brne .Lresolve_dx
    rjmp .Lresolve_next_b
.Lresolve_dx:
    ld r18,Y
    ldd r19,Y+1
    ld r20,Z
    ldd r21,Z+1
    sub r18,r20
    sbc r19,r21
    sbrs r19,7
    rjmp .Lresolve_dx_abs
    NEG16 r18,r19
.Lresolve_dx_abs:
    cpi r18,lo8(768)
    ldi r20,hi8(768)
    cpc r19,r20
    brlt .Lresolve_dy
    rjmp .Lresolve_check_a
.Lresolve_dy:
    ldd r18,Y+2
    ldd r19,Y+3
    ldd r20,Z+2
    ldd r21,Z+3
    sub r18,r20
    sbc r19,r21
    sbrs r19,7
    rjmp .Lresolve_dy_abs
    NEG16 r18,r19
.Lresolve_dy_abs:
    cpi r18,lo8(768)
    ldi r20,hi8(768)
    cpc r19,r20
    brlt .Lresolve_pair
    rjmp .Lresolve_check_a
.Lresolve_pair:
    movw r24,r28
    movw r22,r4
    call JnbPairResponse
    tst r24
    breq .Lresolve_check_a
    cpi r24,1
    brne .Lresolve_kill_b
    mov r24,r10
    mov r22,r11
    rjmp .Lresolve_kill
.Lresolve_kill_b:
    mov r24,r11
    mov r22,r10
.Lresolve_kill:
    movw r30,r14
    icall                    /* Immediate effects preserve pair/RNG ordering. */
.Lresolve_check_a:
    ldd r18,Y+JNB_CORE_STATE
    sbrc r18,2
    rjmp .Lresolve_next_a
.Lresolve_next_b:
    movw r26,r4
    adiw r26,JNB_CORE_PLAYER_SIZE
    movw r4,r26
    inc r11
    lsl r13
    lsr r9
    lsr r9
    rjmp .Lresolve_b
.Lresolve_next_a:
    adiw r28,JNB_CORE_PLAYER_SIZE
    inc r10
    lsl r12
    lsr r7
    lsr r7
    ldi r18,4
    cp r10,r18
    breq .Lresolve_clamp_init
    rjmp .Lresolve_a
.Lresolve_clamp_init:
    movw r28,r2
    clr r10
    ldi r18,1
    mov r12,r18
.Lresolve_clamp:
    mov r18,r6
    and r18,r12
    breq .Lresolve_clamp_next
    ld r18,Y
    ldd r19,Y+1
    sbrc r19,7
    rjmp .Lresolve_clamp_zero
    cpi r18,lo8(21568)
    ldi r20,hi8(21568)
    cpc r19,r20
    brlt .Lresolve_clamp_next
    ldi r18,lo8(21567)
    ldi r19,hi8(21567)
    rjmp .Lresolve_clamp_store
.Lresolve_clamp_zero:
    clr r18
    clr r19
.Lresolve_clamp_store:
    st Y,r18
    std Y+1,r19
    std Y+4,r1
    std Y+5,r1
.Lresolve_clamp_next:
    adiw r28,JNB_CORE_PLAYER_SIZE
    inc r10
    lsl r12
    ldi r18,4
    cp r10,r18
    brne .Lresolve_clamp
 .irp reg,r29,r28,r16,r15,r14,r13,r12,r11,r10,r9,r8,r7,r6,r5,r4,r3,r2
    pop \reg
 .endr
    ret
.size JnbResolvePlayers,.-JnbResolvePlayers
