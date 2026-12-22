/* Falling eggs: position integration, wrap, gravity and platform response.
 * Uses the assembly collision core. Y preserves ram+slot across the collision
 * and countdown callbacks; no static or stack-local scratch is allocated. */
#include "joust_asm_offsets.h"
#include "native_packed_flags_avr.inc"
.macro FLOAD reg,offset
    JP_OFFSET \offset
    movw r30,r28
    subi r30,lo8(-.JPoffset)
    sbci r31,hi8(-.JPoffset)
    JP_LOAD \reg,\offset
.endm
.macro FSTORE reg,offset
    JP_OFFSET \offset
    movw r30,r28
    subi r30,lo8(-.JPoffset)
    sbci r31,hi8(-.JPoffset)
    JP_STORE \reg,\offset
.endm
.macro FTABLE reg,table
    ldi r30,lo8(\table)
    ldi r31,hi8(\table)
    add r30,r20
    adc r31,r1
    lpm \reg,Z
.endm
.section .text.UpdateEggPhysicsAndPlatformInteraction,"ax",@progbits
.global UpdateEggPhysicsAndPlatformInteraction
.type UpdateEggPhysicsAndPlatformInteraction,@function
UpdateEggPhysicsAndPlatformInteraction:
    push r28
    push r29
    ldi r28,lo8(ram)
    ldi r29,hi8(ram)
    add r28,r24
    adc r29,r1
    FLOAD r20,JO_GameObjectXVelocity
    subi r20,-5
    lds r18,ram+JO_Temp61
    sbrc r20,7
    rjmp .Lclamp_max
    cp r20,r18
    brsh .Lclamp_min
.Lclamp_max:
    mov r20,r18
.Lclamp_min:
    lds r18,ram+JO_Temp60
    cp r18,r20
    brsh .Lx_velocity
    mov r20,r18
.Lx_velocity:
    mov r18,r20
    subi r18,5
    FSTORE r18,JO_GameObjectXVelocity
    FLOAD r18,JO_GameObjectXCoordLo
    FLOAD r19,JO_GameObjectXCoordHi
    FTABLE r22,XPositionIncrementTableLoLUT
    FTABLE r23,XPositionIncrementTableHiLUT
    add r18,r22
    adc r19,r23
    FSTORE r18,JO_GameObjectXCoordLo
    FSTORE r19,JO_GameObjectXCoordHi
    mov r20,r28
    subi r20,lo8(ram)
    FTABLE r22,ObjectScreenWrapXRightEdgeLUT
    cp r22,r19
    brsh .Lleft_wrap
    FTABLE r19,ObjectScreenWrapXLeftEdgeLUT
    rjmp .Lstore_wrap
.Lleft_wrap:
    FTABLE r23,ObjectScreenWrapXLeftEdgeLUT
    cp r19,r23
    brsh .Lgravity
    mov r19,r22
.Lstore_wrap:
    FSTORE r19,JO_GameObjectXCoordHi
.Lgravity:
    FLOAD r18,JO_GameObjectYVelocityLo
    FLOAD r19,JO_GameObjectYVelocityHi
    lds r20,ram+JO_Temp64
    add r18,r20
    adc r19,r1
    sbrc r19,7
    rjmp .Lrise_limit
    lds r20,ram+JO_Temp62
    cp r20,r19
    brsh .Lstore_gravity
    rjmp .Llimit
.Lrise_limit:
    lds r20,ram+JO_Temp63
    cp r19,r20
    brsh .Lstore_gravity
.Llimit:
    clr r18
    mov r19,r20
.Lstore_gravity:
    FSTORE r19,JO_GameObjectYVelocityHi
    FSTORE r18,JO_GameObjectYVelocityLo
    FLOAD r22,JO_GameObjectYCoordLo
    FLOAD r23,JO_GameObjectYCoordHi
    add r22,r18
    adc r23,r19
    FSTORE r22,JO_GameObjectYCoordLo
    FSTORE r23,JO_GameObjectYCoordHi
    mov r24,r28
    subi r24,lo8(ram)
    ldi r22,4
    call CheckPlatformCollisionWithPoint
    tst r24
    brne .Lcollision
    rjmp .Lphysics_done
.Lcollision:
    FSTORE r1,JO_GameObjectDirection
    sbrs r24,7
    rjmp .Lsides
    FLOAD r18,JO_GameObjectYVelocityLo
    FLOAD r19,JO_GameObjectYVelocityHi
    FLOAD r20,JO_GameObjectXVelocity
    tst r19
    brne .Ltop_bounce
    tst r20
    brne .Ltop_bounce
    cpi r18,40
    brsh .Ltop_bounce
    FSTORE r1,JO_ObjectWiggleAnimation
    FSTORE r1,JO_GameObjectInAir
    FSTORE r1,JO_GameObjectYVelocityLo
    call CalculateLevelDifficultyRandomTimer
    lds r18,ram+JO_Temp5E
    FSTORE r18,JO_GameObjectCountdownLo
    lds r18,ram+JO_Temp5F
    FSTORE r18,JO_GameObjectCountdownHi
    rjmp .Lcollision_coords
.Ltop_bounce:
    /* Two's-complement negation, then signed divide by two toward zero. */
    com r19
    neg r18
    sbci r19,255
    sbrs r19,7
    rjmp .Lhalf
    subi r18,255
    sbci r19,255
.Lhalf:
    asr r19
    ror r18
    FSTORE r19,JO_GameObjectYVelocityHi
    FSTORE r18,JO_GameObjectYVelocityLo
    tst r20
    brne 1f
    rjmp .Lphysics_done
1:
    rjmp .Ldecelerate
.Lsides:
    sbrs r24,0
    rjmp .Lvertical
    FLOAD r20,JO_GameObjectXVelocity
    sbrs r20,7
    neg r20
    rjmp .Lstore_x_bounce
.Lvertical:
    mov r18,r24
    andi r18,6
    breq .Lright_side
    FLOAD r18,JO_GameObjectYVelocityLo
    FLOAD r19,JO_GameObjectYVelocityHi
    sbrs r19,7
    rjmp .Lstore_y_bounce
    com r19
    neg r18
    sbci r19,255
.Lstore_y_bounce:
    FSTORE r19,JO_GameObjectYVelocityHi
    FSTORE r18,JO_GameObjectYVelocityLo
    FLOAD r20,JO_GameObjectXVelocity
.Ldecelerate:
    sbrc r20,7
    rjmp .Ldecelerate_left
    dec r20
    rjmp .Lstore_x_bounce
.Ldecelerate_left:
    inc r20
    rjmp .Lstore_x_bounce
.Lright_side:
    sbrs r24,3
    rjmp .Lphysics_done
    FLOAD r20,JO_GameObjectXVelocity
    sbrc r20,7
    neg r20
.Lstore_x_bounce:
    FSTORE r20,JO_GameObjectXVelocity
.Lcollision_coords:
    lds r18,ram+JO_Temp65
    FSTORE r18,JO_GameObjectXCoordHi
    lds r18,ram+JO_Temp66
    FSTORE r18,JO_GameObjectYCoordHi
.Lphysics_done:
    pop r29
    pop r28
    ret
.size UpdateEggPhysicsAndPlatformInteraction,.-UpdateEggPhysicsAndPlatformInteraction
