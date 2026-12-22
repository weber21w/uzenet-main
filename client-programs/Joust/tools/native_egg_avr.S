/* Egg state machine: exact byte wrapping/order from src/egg.c.
 * Y holds ram+slot across C calls. No static scratch.
 * Falling physics and shared platform collision are native assembly too. */
#include "joust_asm_offsets.h"
#include "native_packed_flags_avr.inc"
.macro ELOAD reg,offset
    JP_OFFSET \offset
    movw r30,r28
    subi r30,lo8(-.JPoffset)
    sbci r31,hi8(-.JPoffset)
    JP_LOAD \reg,\offset
.endm
.macro ESTORE reg,offset
    JP_OFFSET \offset
    movw r30,r28
    subi r30,lo8(-.JPoffset)
    sbci r31,hi8(-.JPoffset)
    JP_STORE \reg,\offset
.endm
.macro ERETURN
    pop r29
    pop r28
    ret
.endm
.section .text.RunEggObjectProcessing,"ax",@progbits
.global RunEggObjectProcessing
.type RunEggObjectProcessing,@function
RunEggObjectProcessing:
    ldi r30,lo8(ram+JO_GameObjectState)
    ldi r31,hi8(ram+JO_GameObjectState)
    add r30,r24
    adc r31,r1
    ld r18,Z
    tst r18
    brne 1f
    ret
1:  JP_OFFSET JO_GameObjectInAir
    ldi r30,lo8(ram+.JPoffset)
    ldi r31,hi8(ram+.JPoffset)
    add r30,r24
    adc r31,r1
    JP_LOAD r18,JO_GameObjectInAir
    tst r18
    breq .Legg_ground
    ldi r18,JO_EGG_WEIGHT_FACTOR
    sts ram+JO_Temp64,r18
    ldi r18,JO_EGG_MAX_RISE_SPEED_NEG
    sts ram+JO_Temp63,r18
    ldi r18,JO_EGG_MAX_FALL_SPEED
    sts ram+JO_Temp62,r18
    ldi r18,JO_EGG_X_SPEED_LUT_MAX_CLAMP_INDEX
    sts ram+JO_Temp61,r18
    ldi r18,JO_EGG_X_SPEED_LUT_MIN_CLAMP_INDEX
    sts ram+JO_Temp60,r18
    jmp UpdateEggPhysicsAndPlatformInteraction
.Legg_ground:
    lds r18,ram+JO_LevelBCD
    cpi r18,3
    breq .Legg_slip
    jmp RunGroundedEggObjectProcessing
.Legg_slip:
    /* Native edge check preserves the object slot in r24. */
    call CheckIfEggSlippingOffPlatform
    lds r18,ram+JO_Temp60
    tst r18
    breq .Legg_fell
    jmp RunGroundedEggObjectProcessing
.Legg_fell:
    JP_OFFSET JO_GameObjectInAir
    ldi r30,lo8(ram+.JPoffset)
    ldi r31,hi8(ram+.JPoffset)
    add r30,r24
    adc r31,r1
    ldi r18,1
    JP_STORE r18,JO_GameObjectInAir
    ret
.size RunEggObjectProcessing,.-RunEggObjectProcessing
.section .text.RunGroundedEggObjectProcessing,"ax",@progbits
.global RunGroundedEggObjectProcessing
.type RunGroundedEggObjectProcessing,@function
RunGroundedEggObjectProcessing:
    push r28
    push r29
    ldi r28,lo8(ram)
    ldi r29,hi8(ram)
    add r28,r24
    adc r29,r1
.Lstate:
    ELOAD r18,JO_GameObjectState
    cpi r18,JO_EggState_StandingRider
    brne 1f
    rjmp .Ldone
1:  ELOAD r19,JO_GameObjectCountdownLo
    dec r19
    st Z,r19
    breq 2f
    rjmp .Ldone
2:  cpi r18,JO_EggState_Hatching
    brne .Lnot_hatching
    ELOAD r18,JO_GameObjectCountdownHi
    andi r18,7
    breq 3f
    ldi r24,JO_SFX_EggWigglingHatching
    call ScheduleSFX
3:  ELOAD r18,JO_GameObjectCountdownHi
    dec r18
    st Z,r18
    brne .Lwiggle
    ldi r18,JO_EggState_RiderOnShell
    ESTORE r18,JO_GameObjectState
    ldi r18,15
    rjmp .Lstore_lo
.Lwiggle:
    ELOAD r18,JO_ObjectWiggleAnimation
    ldi r19,1
    eor r18,r19
    st Z,r18
    ldi r18,10
    rjmp .Lstore_lo
.Lnot_hatching:
    cpi r18,JO_EggState_RiderOnShell
    brne .Lwaiting
    rjmp .Lspawn
.Lwaiting:
    ELOAD r18,JO_GameObjectCountdownHi
    dec r18
    st Z,r18
    breq .Lhatch_allowed
    sbrs r18,7
    rjmp .Ldone
.Lhatch_allowed:
    lds r18,ram+JO_Difficulty
    cpi r18,JO_Difficulty_Beginner
    breq .Ldone
    lds r18,ram+JO_EnemyBirdCount
    lds r19,ram+JO_MaxEnemyBirdCount
    cp r18,r19
    brlo .Lhatch
    ESTORE r1,JO_GameObjectCountdownHi
    ldi r18,10
.Lstore_lo:
    ESTORE r18,JO_GameObjectCountdownLo
.Ldone:
    ERETURN
.Lhatch:
    inc r18
    sts ram+JO_EnemyBirdCount,r18
    ldi r18,JO_EggState_Hatching
    ESTORE r18,JO_GameObjectState
    ldi r18,5
    ESTORE r18,JO_GameObjectCountdownLo
    ldi r18,10
    ESTORE r18,JO_GameObjectCountdownHi
    ldi r24,JO_SFX_EggWigglingHatching
    pop r29
    pop r28
    jmp ScheduleSFX
.size RunGroundedEggObjectProcessing,.-RunGroundedEggObjectProcessing

/* Standing rider -> offscreen hunter; Y initially addresses the egg slot. */
.Lspawn:
    mov r25,r28
    subi r25,lo8(ram)
    ldi r18,JO_EggState_StandingRider
    ESTORE r18,JO_GameObjectState
    ldi r30,lo8(ram+JO_GameObjectState+2)
    ldi r31,hi8(ram+JO_GameObjectState+2)
    ldi r20,2
.Ldead:
    ld r18,Z+
    tst r18
    breq .Lfound
    inc r20
    cpi r20,10
    brne .Ldead
.Lfound:
    ESTORE r20,JO_GameObjectHunterIndex
    ELOAD r22,JO_GameObjectYCoordHi
    ELOAD r23,JO_GameObjectXCoordHi
    ldi r24,255
    ldi r21,6
.Lplatform:
    ldi r30,lo8(PlatformTopCoordinate)
    ldi r31,hi8(PlatformTopCoordinate)
    add r30,r21
    adc r31,r1
    lpm r18,Z
    cp r22,r18
    brne .Lnext_platform
    ldi r30,lo8(PlatformLeftsideCoordinate)
    ldi r31,hi8(PlatformLeftsideCoordinate)
    add r30,r21
    adc r31,r1
    lpm r18,Z
    cp r23,r18
    brlo .Lnext_platform
    ldi r30,lo8(PlatformRightsideCoordinate)
    ldi r31,hi8(PlatformRightsideCoordinate)
    add r30,r21
    adc r31,r1
    lpm r18,Z
    cp r23,r18
    brsh .Lnext_platform
    ldi r24,1
    rjmp .Ldirection_found
.Lnext_platform:
    dec r21
    brpl .Lplatform
.Ldirection_found:
    ELOAD r18,JO_ObjectBirdLevelAndType
    ldi r28,lo8(ram)
    ldi r29,hi8(ram)
    add r28,r20
    adc r29,r1
    ESTORE r18,JO_ObjectBirdLevelAndType
    ESTORE r25,JO_GameObjectPreyIndex
    ESTORE r24,JO_GameObjectDirection
    ldi r18,2
    ldi r19,26
    sbrs r24,7
    rjmp .Lright
    ldi r18,253
    ldi r19,190
.Lright:
    ESTORE r18,JO_GameObjectXVelocity
    ESTORE r19,JO_GameObjectXCoordHi
    subi r22,15
    ESTORE r22,JO_GameObjectYCoordHi
    ldi r18,1
    ESTORE r18,JO_GameObjectInAir
    ESTORE r18,JO_GameObjectAIMode
    ESTORE r18,JO_GameObjectTimerResetValue
    ESTORE r18,JO_GameObjectEventTimer1
    ldi r18,JO_State_BirdSeekingRider
    ESTORE r18,JO_GameObjectState
    ESTORE r1,JO_GameObjectPlatformSkipState
    ESTORE r1,JO_GameObjectSkidDirection
    ESTORE r1,JO_GameObjectAlive
#ifdef JO_FootstepPackedFlags
    /* The no-free-bird sentinel is slot ten: index+10 aliases timer slot zero. */
    cpi r20,10
    breq .Lclear_foot_alias
    ESTORE r1,JO_GameObjectFootstepAnimIndex
    rjmp .Lclear_foot_done
.Lclear_foot_alias:
    sts ram+JO_GameObjectFootstepAnimTimer,r1
.Lclear_foot_done:
#endif
    ldi r30,lo8(.Lclear_fields)
    ldi r31,hi8(.Lclear_fields)
#ifdef JO_FootstepPackedFlags
    ldi r18,5
#else
    ldi r18,6
#endif
.Lclear:
    lpm r26,Z+
    lpm r27,Z+
    add r26,r28
    adc r27,r29
    st X,r1
    dec r18
    brne .Lclear
    ldi r30,lo8(ram+JO_GameObjectAITargetDelayTimer)
    ldi r31,hi8(ram+JO_GameObjectAITargetDelayTimer)
    add r30,r25
    adc r31,r1
    st Z,r1
    ERETURN
.section .progmem.egg_clear,"a",@progbits
.Lclear_fields:
    .word JO_GameObjectChargingTimer,JO_GameObjectFootstepAnimTimer
#ifndef JO_FootstepPackedFlags
    .word JO_GameObjectFootstepAnimIndex
#endif
    .word JO_GameObjectYVelocityLo,JO_GameObjectYVelocityHi,JO_GameObjectAnimationFrame
