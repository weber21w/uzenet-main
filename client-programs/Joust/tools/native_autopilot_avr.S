/* Autopilot and per-wave AI setup. C remains the independent oracle. */
#include "joust_asm_offsets.h"
#include "native_wave_flags_avr.inc"
#include "native_packed_flags_avr.inc"
.macro PBASE
    ldi r26,lo8(ram)
    ldi r27,hi8(ram)
    add r26,r24
    adc r27,r1
.endm
.macro PLOAD reg,offset
    JP_OFFSET \offset
    movw r30,r26
    subi r30,lo8(-(.JPoffset))
    sbci r31,hi8(-(.JPoffset))
    JP_LOAD \reg,\offset
.endm
.macro PSTORE reg,offset
    JP_OFFSET \offset
    movw r30,r26
    subi r30,lo8(-(.JPoffset))
    sbci r31,hi8(-(.JPoffset))
    JP_STORE \reg,\offset
.endm
.macro PTAIL target
    mov r24,r16
    pop r16
    jmp \target
.endm
.section .text.BirdFlapOrAction,"ax",@progbits
.global BirdFlapOrAction
.type BirdFlapOrAction,@function
BirdFlapOrAction:
    PBASE
    PLOAD r18,JO_GameObjectState
    cpi r18,JO_State_TrollHasBird
    breq 1f
    PLOAD r18,JO_GameObjectXVelocity
    PLOAD r19,JO_GameObjectDirection
    add r18,r19
    PSTORE r18,JO_GameObjectXVelocity
    jmp ApplyBirdFlapPhysics
1:  ret
.size BirdFlapOrAction,.-BirdFlapOrAction

.section .text.AutoPilotBirdLogic,"ax",@progbits
.global AutoPilotBirdLogic
.type AutoPilotBirdLogic,@function
AutoPilotBirdLogic:
    push r16
    mov r16,r24
    PBASE
    PLOAD r22,JO_GameObjectState
    cpi r22,JO_State_BirdSeekingRider
    brlo 1f
    call EnemyBirdIsSeekingRider
    mov r24,r16
    PBASE
1:  PLOAD r18,JO_GameObjectInAir
    tst r18
    brne .Parena
    PLOAD r18,JO_GameObjectXVelocity
    tst r18
    brne 2f
    PLOAD r18,JO_GameObjectDirection
    PSTORE r18,JO_GameObjectXVelocity
    rjmp .Parena
2:  PLOAD r18,JO_GameObjectSkidDirection
    tst r18
    breq .Parena
    rjmp .Pdone
.Parena:
    PLOAD r18,JO_GameObjectYCoordHi
    cpi r18,JO_BIRD_LOWER_ARENA_EVENT_TIMER_CLEAR_Y
    brlo 3f
    PSTORE r1,JO_GameObjectEventTimer1
    rjmp .Pevent
3:  ldi r20,JO_BIRD_LOWER_ARENA_SOFT_DIVE_MIN_YVEL_HI
    cpi r18,JO_BIRD_LOWER_ARENA_SOFT_DIVE_GUARD_Y
    brsh 4f
    cpi r18,JO_BIRD_LOWER_ARENA_HARD_DIVE_GUARD_Y
    brlo .Pevent
    ldi r20,JO_BIRD_LOWER_ARENA_HARD_DIVE_MIN_YVEL_HI
4:  PLOAD r18,JO_GameObjectYVelocityHi
    sbrc r18,7
    rjmp .Pevent
    cp r18,r20
    brlo .Pevent
    PLOAD r18,JO_ObjectBirdLevelAndType
    ldi r30,lo8(AITimerDistantAggressive_ByType)
    ldi r31,hi8(AITimerDistantAggressive_ByType)
    add r30,r18
    adc r31,r1
    lpm r18,Z
    PSTORE r18,JO_GameObjectTimerResetValue
.Pevent:
    PLOAD r18,JO_GameObjectEventTimer1
    tst r18
    breq 5f
    dec r18
    st Z,r18
    rjmp .Pafter_event
5:  PLOAD r18,JO_GameObjectAnimationFrame
    tst r18
    breq .Pflap
    cpi r18,2
    breq .Pflap
    PSTORE r1,JO_GameObjectAnimationFrame
    PLOAD r18,JO_GameObjectTimerResetValue
    PSTORE r18,JO_GameObjectEventTimer1
    rjmp .Pafter_event
.Pflap:
    PLOAD r18,JO_GameObjectTimerResetValue
    PSTORE r18,JO_GameObjectEventTimer1
    mov r24,r16
    call BirdFlapOrAction
    mov r24,r16
    PBASE
.Pafter_event:
    PLOAD r18,JO_GameObjectState
    cpi r18,JO_State_BirdSeekingRider
    brsh .Pdone
    PLOAD r18,JO_GameObjectAITimerLo
    dec r18
    st Z,r18
    PLOAD r19,JO_GameObjectAITimerHi
    sbrc r19,7
    rjmp .Pexpired
    cpi r18,255
    brne 6f
    dec r19
6:  st Z,r19
    sbrs r19,7
    rjmp .Paltitude
.Pexpired:
    PLOAD r18,JO_GameObjectAlive
    tst r18
    breq .Paltitude
    PTAIL BirdAI_ReTargetOrYAdjust
.Paltitude:
    PTAIL AdjustBirdYBasedOnAltitudeAndResetEventTimer
.Pdone:
    pop r16
    ret
.size AutoPilotBirdLogic,.-AutoPilotBirdLogic

.section .text.UpdateAIParametersForLevel,"ax",@progbits
.global UpdateAIParametersForLevel
.type UpdateAIParametersForLevel,@function
UpdateAIParametersForLevel:
    lds r20,ram+JO_Level
    lds r21,ram+JO_Difficulty
    ldi r18,JO_TROLL_MINIMUM_GRAB_BASE_Y
    sub r18,r20
    sts ram+JO_TrollMinimumGrabYCoord,r18
    subi r18,JO_TROLL_MINIMUM_TARGET_Y_OFFSET
    sts ram+JO_TrollMinimumTargetYCoord,r18
    mov r18,r20
    add r18,r21
    add r18,r21
    lsl r18
    subi r18,lo8(-JO_TROLL_PULL_BASE_VELOCITY)
    sts ram+JO_TrollPullingVelocity,r18
    mov r22,r18
    lsl r18
    sbrs r22,7
    lsl r18
    com r18
    sts ram+JO_EnemyAITargetDelayBase,r18
    ldi r18,JO_BIRD_PHYSICS_MAX_EARLY_BEGINNER_FAST
    ldi r19,JO_BIRD_PHYSICS_MIN_EARLY_BEGINNER_FAST
    ldi r22,JO_BIRD_PHYSICS_EARLY_FAST_TYPE_COUNT
    cpi r20,JO_BIRD_PHYSICS_EARLY_LEVEL_CUTOFF
    brlo 1f
    ldi r18,JO_BIRD_PHYSICS_MAX_LATER_BEGINNER_FAST
    ldi r19,JO_BIRD_PHYSICS_MIN_LATER_BEGINNER_FAST
    ldi r22,JO_BIRD_PHYSICS_LATER_FAST_TYPE_COUNT
1:  tst r21
    breq 2f
    dec r18
    inc r19
2:  ldi r26,lo8(ram+JO_BirdPhysicsIndexMaxByType)
    ldi r27,hi8(ram+JO_BirdPhysicsIndexMaxByType)
    ldi r30,lo8(ram+JO_BirdPhysicsIndexMinByType)
    ldi r31,hi8(ram+JO_BirdPhysicsIndexMinByType)
    clr r20
3:  cp r20,r22
    brne 4f
    dec r18
    inc r19
4:  st X+,r18
    st Z+,r19
    inc r20
    cpi r20,JO_BIRD_PHYSICS_VALID_TYPE_COUNT
    brlo 3b
    JW_RESET r18
    ret
.size UpdateAIParametersForLevel,.-UpdateAIParametersForLevel
