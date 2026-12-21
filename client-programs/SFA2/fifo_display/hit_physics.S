/* GPL-3.0-or-later. Interruptible air/reaction physics, original units.
 * AirInit uses the exact modular sum of the old jump loop; all16-bit updates
 * wrap identically, including arbitrary age and direction bytes. No new SRAM. */
#include <avr/io.h>
.macro FUNC name
.section .text.\name,"ax",@progbits
.global \name
.type \name,@function
\name:
.endm
FUNC AirInit
    movw r30,r24
    mov r21,r18
    ldi r24,lo8(1368)
    ldi r25,hi8(1368)
    clr r18
    clr r19
    clr r23
    cpi r20,1
    brne 1f
    ldi r24,lo8(1344)
    ldi r25,hi8(1344)
    ldi r18,lo8(597)
    ldi r19,hi8(597)
    ldi r23,253
    rjmp 2f
1:  cpi r20,2
    brne 2f
    ldi r24,lo8(1392)
    ldi r25,hi8(1392)
    ldi r18,lo8(-682)
    ldi r19,hi8(-682)
    ldi r23,3
2:  clr r0
    sbrc r23,7
    com r0
    clr r26
    clr r27
    cpi r22,4
    brsh 1f
    ldi r22,4
1:  subi r22,4
    breq .Lair_init_seed_ready
.Lair_init_seed_loop:
    add r26,r24
    adc r27,r25
    sbiw r24,60
    add r18,r23
    adc r19,r0
    dec r22
    brne .Lair_init_seed_loop
.Lair_init_seed_ready:
    st Z,r26
    std Z+1,r27
    std Z+2,r24
    std Z+3,r25
2:  ldi r24,lo8(341)
    ldi r25,hi8(341)
    cpi r16,0
    brne 1f
    ldi r24,lo8(170)
    ldi r25,hi8(170)
    rjmp 2f
1:  cpi r16,1
    brne 2f
    ldi r24,lo8(256)
    ldi r25,hi8(256)
2:  sbrc r19,7
    rjmp .Lair_init_negative
    add r18,r24
    adc r19,r25
    rjmp .Lair_init_face
.Lair_init_negative:
    sub r18,r24
    sbc r19,r25
.Lair_init_face:
    tst r21
    breq 1f
    neg r19
    neg r18
    sbci r19,0
1:  std Z+4,r18
    std Z+5,r19
    std Z+6,r1
    ldi r18,16
    std Z+7,r18
    std Z+8,r1
    ret
FUNC ReactionAdvance
    movw r30,r24
    ldd r18,Z+10
    cpi r18,128
    brne 1f
    ldd r18,Z+11
    tst r18
    brne 1f
    jmp AirReactionAdvance
1:
    ld r18,Z
    ldd r19,Z+1
    ldd r20,Z+2
    ldd r21,Z+3
    ldd r22,Z+4
    ldd r23,Z+5
    clr r24
    sbrc r23,7
    com r24
    add r18,r22
    adc r19,r23
    adc r20,r24
    adc r21,r24
    sbrc r21,7
    rjmp .Lreaction_ground
    st Z,r18
    std Z+1,r19
    std Z+2,r20
    std Z+3,r21
    rjmp .Lreaction_gravity
.Lreaction_ground:
    st Z,r1
    std Z+1,r1
    std Z+2,r1
    std Z+3,r1
.Lreaction_gravity:
    ldd r18,Z+11
    ldi r19,54
    cpi r18,1
    breq .Lreaction_velocity
    ldd r20,Z+10
    ldi r19,90
    cpi r20,4
    breq .Lreaction_velocity
    ldi r19,72
    cpi r20,1
    breq .Lreaction_velocity
    ldi r19,0
    cpi r18,6
    breq .Lreaction_velocity
    ldi r19,63
.Lreaction_velocity:
    sub r22,r19
    sbc r23,r1
    std Z+4,r22
    std Z+5,r23
    ldd r22,Z+6
    ldd r23,Z+7
    mov r26,r23
    sbrs r23,7
    rjmp 1f
    neg r23
    neg r22
    sbci r23,0
1:  ldi r24,25
    mul r22,r24
    movw r18,r0
    mul r23,r24
    add r19,r0
    clr r1
    ldd r20,Z+8
    ldd r21,Z+9
    call CombatShared26
    std Z+8,r18
    std Z+9,r19
    sbrc r26,7
    neg r24
    ret
FUNC ReactionBounce
    movw r30,r24
    ldd r18,Z+10
    andi r18,127
    std Z+10,r18
    ldi r24,lo8(480)
    ldi r25,hi8(480)
    ldi r22,lo8(426)
    ldi r23,hi8(426)
    cpi r18,1
    brne 1f
    ldi r24,lo8(192)
    ldi r25,hi8(192)
    ldi r22,lo8(170)
    ldi r23,hi8(170)
1:  std Z+4,r24
    std Z+5,r25
    ldd r18,Z+7
    sbrs r18,7
    rjmp 1f
    neg r23
    neg r22
    sbci r23,0
1:  std Z+6,r22
    std Z+7,r23
    ldi r24,1
    std Z+11,r24
    ldi r24,4
    std Z+13,r24
    ret
FUNC ReactionAnimation
    movw r30,r24
    ldi r24,1
    ldd r18,Z+11
    tst r18
    brne .Lreaction_animation_done
    ldd r18,Z+13
    cpi r18,9
    brne .Lreaction_ordinary_animation
    tst r22
    breq .Lreaction_animation_done
    ldd r18,Z+5
    sbrs r18,7
    ret
    clr r24
    ret
.Lreaction_ordinary_animation:
    ldd r18,Z+5
    sbrs r18,7
    rjmp .Lreaction_animation_hold
    tst r22
    brne .Lreaction_animation_hold
    ldd r18,Z+12
    tst r18
    brne .Lreaction_animation_done
    ldd r18,Z+10
    cpi r18,6
    breq .Lreaction_animation_done
    inc r24
    ret
.Lreaction_animation_hold:
    clr r24
.Lreaction_animation_done:
    ret
FUNC StepReaction
    push r16
    push r28
    push r29
    mov r16,r24
    call GameActor
    movw r28,r26
    call StepReactionPointer
    movw r24,r30
    call ReactionAdvance
    clr r25
    sbrc r24,7
    com r25
    ld r18,Y
    call CombatShared7
    call StepReactionPointer
    ld r18,Z
    ldd r19,Z+1
    ldd r20,Z+2
    ldd r21,Z+3
    ldi r24,255
    add r18,r24
    adc r19,r1
    adc r20,r1
    adc r21,r1
    /* For nonnegative sum<2^24, x=sum>>8<=65535 and x*5/7
     * fits16bits. Values x>=180 cap to127 without division. */
    tst r21
    brne .Lreaction_wide_lift
    tst r20
    brne .Lreaction_lift_cap
    cpi r19,180
    brsh .Lreaction_lift_cap
    ldi r24,5
    mul r19,r24
    movw r24,r0
    clr r1
    ldi r22,7
    clr r23
    call __udivmodhi4
    mov r24,r22
    rjmp .Lreaction_lift_store
.Lreaction_wide_lift:
    /* Signed32 >>8, multiply5, signed /7, then cast quotient to16bits.
     * ReactionAdvance has just saturated height to nonnegative. Addition255
     * can still wrap signed32; retain that signed behavior at the boundary. */
    mov r18,r19
    mov r19,r20
    mov r20,r21
    /* ReactionAdvance leaves height>=0. The addition255 can wrap into
     * the negative range only with shifted height exactly-8388608. Its
     * scaled signed quotient is-5991862, low16=37450, which caps to127.
     * Every other numerator is nonnegative and uses unsigned division. */
    sbrc r20,7
    rjmp .Lreaction_lift_cap
    clr r21
    movw r22,r18
    movw r24,r20
    lsl r18
    rol r19
    rol r20
    rol r21
    lsl r18
    rol r19
    rol r20
    rol r21
    add r22,r18
    adc r23,r19
    adc r24,r20
    adc r25,r21
    ldi r18,7
    clr r19
    clr r20
    clr r21
    call __udivmodsi4
    /* libgcc quotient18..21, not its remainder22..25. */
    movw r24,r18
    tst r25
    brne .Lreaction_lift_cap
    cpi r24,128
    brlo .Lreaction_lift_store
.Lreaction_lift_cap:
    ldi r24,127
.Lreaction_lift_store:
    std Y+6,r24
    jmp CombatRestore4
.type StepReactionPointer,@function
StepReactionPointer:
    ldi r18,14
    mul r16,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+103))
    sbci r31,hi8(-(game+103))
    ret
