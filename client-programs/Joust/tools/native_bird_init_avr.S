/* Bird initialization and pure spawn AI/timer helpers. No private SRAM.
 * The RNG is the only callback. Timer index is saved before it; level and
 * difficulty are read again afterward. Game carry remains RNG-owned. */
#include "joust_asm_offsets.h"
#include "native_packed_flags_avr.inc"
.macro NILOOK reg,table,index
    ldi r30,lo8(\table)
    ldi r31,hi8(\table)
    add r30,\index
    adc r31,r1
    lpm \reg,Z
.endm
.macro NIPTR offset
    JP_OFFSET \offset
    movw r30,r28
    subi r30,lo8(-(.JPoffset))
    sbci r31,hi8(-(.JPoffset))
.endm
.macro NISTORE reg,offset
    JP_OFFSET \offset
    NIPTR \offset
    JP_STORE \reg,\offset
.endm
.section .text.GetBirdSpawnProgressionValue,"ax",@progbits
.global GetBirdSpawnProgressionValue
.type GetBirdSpawnProgressionValue,@function
GetBirdSpawnProgressionValue:
    cpi r24,JO_BIRD_SPAWN_PROGRESS_LEVEL_CAP
    brlo 1f
    ldi r24,JO_BIRD_SPAWN_PROGRESS_LEVEL_CAP
1:  lsr r24
    add r24,r22
    ret
.size GetBirdSpawnProgressionValue,.-GetBirdSpawnProgressionValue

.section .text.GetBirdSpawnTurnTimerBucket,"ax",@progbits
.global GetBirdSpawnTurnTimerBucket
.type GetBirdSpawnTurnTimerBucket,@function
GetBirdSpawnTurnTimerBucket:
    call GetBirdSpawnProgressionValue
    cpi r24,JO_BIRD_SPAWN_TURN_TIMER_BUCKET_MAX+1
    brlo 1f
    ldi r24,JO_BIRD_SPAWN_TURN_TIMER_BUCKET_MAX
1:  ret
.size GetBirdSpawnTurnTimerBucket,.-GetBirdSpawnTurnTimerBucket

.section .text.GetBirdSpawnTurnTimerIndex,"ax",@progbits
.global GetBirdSpawnTurnTimerIndex
.type GetBirdSpawnTurnTimerIndex,@function
GetBirdSpawnTurnTimerIndex:
    cpi r24,JO_BIRD_SPAWN_TURN_TIMER_VALID_TYPE_COUNT
    brlo 1f
    ldi r24,JO_BIRD_SPAWN_TIMER_INVALID_INDEX
    ret
1:  push r16
    mov r16,r24
    mov r24,r22
    mov r22,r20
    call GetBirdSpawnTurnTimerBucket
    lsl r16
    lsl r16
    add r24,r16
    pop r16
    ret
.size GetBirdSpawnTurnTimerIndex,.-GetBirdSpawnTurnTimerIndex

.section .text.GetBirdSpawnAITimerBucket,"ax",@progbits
.global GetBirdSpawnAITimerBucket
.type GetBirdSpawnAITimerBucket,@function
GetBirdSpawnAITimerBucket:
    call GetBirdSpawnProgressionValue
    cpi r24,JO_BIRD_SPAWN_AI_TIMER_BUCKET_MAX+1
    brlo 1f
    ldi r24,JO_BIRD_SPAWN_AI_TIMER_BUCKET_MAX
1:  ret
.size GetBirdSpawnAITimerBucket,.-GetBirdSpawnAITimerBucket

.section .text.GetBirdSpawnAITimerLo,"ax",@progbits
.global GetBirdSpawnAITimerLo
.type GetBirdSpawnAITimerLo,@function
GetBirdSpawnAITimerLo:
    call GetBirdSpawnAITimerBucket
    NILOOK r24,AITimerByBirdTypeAndDifficultyLoLUT,r24
    ret
.size GetBirdSpawnAITimerLo,.-GetBirdSpawnAITimerLo

.section .text.GetBirdSpawnAITimerHi,"ax",@progbits
.global GetBirdSpawnAITimerHi
.type GetBirdSpawnAITimerHi,@function
GetBirdSpawnAITimerHi:
    call GetBirdSpawnAITimerBucket
    NILOOK r24,AITimerByBirdTypeAndDifficultyHiLUT,r24
    ret
.size GetBirdSpawnAITimerHi,.-GetBirdSpawnAITimerHi

.section .text.GetBirdSpawnAIMode,"ax",@progbits
.global GetBirdSpawnAIMode
.type GetBirdSpawnAIMode,@function
GetBirdSpawnAIMode:
    cpi r24,JO_BIRD_SPAWN_TURN_TIMER_VALID_TYPE_COUNT
    brsh 2f
    cpi r20,JO_Difficulty_Expert+1
    brsh 2f
    lsl r24
    lsl r24
    add r24,r20
    NILOOK r24,AIModeByBirdTypeAndDifficultyLUT,r24
    cp r24,r22
    brsh 1f
    clr r24
1:  ret
2:  ldi r24,JO_BIRD_SPAWN_AI_MODE_SENTINEL
    ret
.size GetBirdSpawnAIMode,.-GetBirdSpawnAIMode

.section .text.SpawnNewBird,"ax",@progbits
.global SpawnNewBird
.type SpawnNewBird,@function
SpawnNewBird:
    push r17
    push r28
    push r29
    ldi r28,lo8(ram)
    ldi r29,hi8(ram)
    add r28,r24
    adc r29,r1
    NILOOK r18,InitialBirdDirection,r24
    NISTORE r18,JO_GameObjectDirection
    NISTORE r1,JO_GameObjectChargingTimer
    NISTORE r1,JO_GameObjectFootstepAnimTimer
    NISTORE r1,JO_GameObjectFootstepAnimIndex
    NISTORE r1,JO_GameObjectYVelocityLo
    NISTORE r1,JO_GameObjectYVelocityHi
    NISTORE r1,JO_GameObjectYCoordLo
    NISTORE r1,JO_GameObjectXCoordLo
    NISTORE r1,JO_GameObjectXVelocity
    NISTORE r1,JO_GameObjectInAir
    NISTORE r1,JO_GameObjectPlatformSkipState
    NISTORE r1,JO_GameObjectSkidDirection
    NISTORE r1,JO_GameObjectXCoordHi
    NISTORE r1,JO_GameObjectYCoordHi
    NISTORE r1,JO_GameObjectAITargetDelayTimer
    ldi r18,2
    NISTORE r18,JO_GameObjectAnimationFrame
    NIPTR JO_ObjectBirdLevelAndType
    ld r17,Z
    mov r24,r17
    lds r22,ram+JO_Level
    lds r20,ram+JO_Difficulty
    call GetBirdSpawnAIMode
    NISTORE r24,JO_GameObjectAIMode
    ldi r18,1
    NISTORE r18,JO_GameObjectAlive
    ldi r18,3
    NISTORE r18,JO_GameObjectTimerResetValue
    NISTORE r18,JO_GameObjectEventTimer1
    ldi r18,JO_State_Born1
    NISTORE r18,JO_GameObjectState
    ldi r18,0x1e
    NISTORE r18,JO_GameObjectCountdownLo
    lds r24,ram+JO_Level
    lds r22,ram+JO_Difficulty
    call GetBirdSpawnProgressionValue
    sts ram+JO_Temp66,r24
    cpi r24,JO_BIRD_SPAWN_TURN_TIMER_BUCKET_MAX+1
    brlo 1f
    ldi r24,JO_BIRD_SPAWN_TURN_TIMER_BUCKET_MAX
1:  sts ram+JO_TempCollisionOverlap,r24
    cpi r17,JO_BIRD_SPAWN_TURN_TIMER_VALID_TYPE_COUNT
    brlo 2f
    ldi r24,JO_BIRD_SPAWN_TIMER_INVALID_INDEX
    rjmp 3f
2:  lsl r17
    lsl r17
    add r24,r17
3:  NISTORE r24,JO_GameObjectTurnTimerIndex
    mov r17,r24
    cpi r17,JO_BIRD_SPAWN_TIMER_INVALID_INDEX
    brne 4f
    clr r17
4:  clr r24
    call ReturnRandInAWithCarry
    andi r24,127
    NILOOK r18,TurnCheckTimerValuesLoLUT,r17
    add r24,r18
    ldi r19,0
    adc r19,r1
    NISTORE r24,JO_GameObjectTurnCheckTimerLo
    NILOOK r18,TurnCheckTimerValuesHiLUT,r17
    add r18,r19
    NISTORE r18,JO_GameObjectTurnCheckTimerHi
    lds r24,ram+JO_Level
    lds r22,ram+JO_Difficulty
    call GetBirdSpawnAITimerBucket
    NILOOK r18,AITimerByBirdTypeAndDifficultyLoLUT,r24
    NISTORE r18,JO_GameObjectAITimerLo
    NILOOK r18,AITimerByBirdTypeAndDifficultyHiLUT,r24
    NISTORE r18,JO_GameObjectAITimerHi
    pop r29
    pop r28
    pop r17
    ret
.size SpawnNewBird,.-SpawnNewBird
