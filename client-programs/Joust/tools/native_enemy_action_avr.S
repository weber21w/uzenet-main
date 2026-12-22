/* Enemy action selection and retargeting. The C implementation remains the
 * independent oracle. Internal leaf contracts preserve X across timer lookup. */
#include "joust_asm_offsets.h"
#include "native_packed_flags_avr.inc"
.macro ABASE
    ldi r26,lo8(ram)
    ldi r27,hi8(ram)
    add r26,r24
    adc r27,r1
.endm
.macro ALOAD reg,offset
    JP_OFFSET \offset
    movw r30,r26
    subi r30,lo8(-(.JPoffset))
    sbci r31,hi8(-(.JPoffset))
    JP_LOAD \reg,\offset
.endm
.macro ASTORE reg,offset
    JP_OFFSET \offset
    movw r30,r26
    subi r30,lo8(-(.JPoffset))
    sbci r31,hi8(-(.JPoffset))
    JP_STORE \reg,\offset
.endm
.macro ATIMER table
    ldi r30,lo8(\table)
    ldi r31,hi8(\table)
    rjmp .Alookup
.endm
.section .text.GetAIActionTimerForCategory,"ax",@progbits
.global GetAIActionTimerForCategory
.type GetAIActionTimerForCategory,@function
GetAIActionTimerForCategory:
    cpi r20,JO_AI_ACTION_VALID_BIRD_TYPE_COUNT
    brlo 1f
    ldi r24,JO_AI_ACTION_INVALID_TIMER
    ret
1:  cpi r24,JO_AIActionCat_CloseDefensive
    breq .Aclose
    cpi r24,JO_AIActionCat_OptimalAttack
    breq .Aattack
    cpi r24,JO_AIActionCat_ModerateEngage
    breq .Aengage
    cpi r24,JO_AIActionCat_FarApproach
    breq .Aapproach
    tst r22
    breq .Adistant_passive
    ATIMER AITimerDistantAggressive_ByType
.Aclose:
    ATIMER AITimerCloseDefensive_ByType
.Aattack:
    tst r22
    breq .Amixed
    ATIMER AITimerAttackAggressive_ByType
.Aengage:
    tst r22
    brne .Amixed
    ATIMER AITimerEngagePassive_ByType
.Aapproach:
    tst r22
    brne .Adistant_passive
    ATIMER AITimerApproachPassive_ByType
.Amixed:
    ATIMER AITimerMixedEngageAttack_ByType
.Adistant_passive:
    ldi r30,lo8(AITimerDistantPassive_Or_ApproachAggressive_ByType)
    ldi r31,hi8(AITimerDistantPassive_Or_ApproachAggressive_ByType)
.Alookup:
    add r30,r20
    adc r31,r1
    lpm r24,Z
    ret
.size GetAIActionTimerForCategory,.-GetAIActionTimerForCategory

.section .text.DetermineAIActionBasedOnProximity,"ax",@progbits
.global DetermineAIActionBasedOnProximity
.type DetermineAIActionBasedOnProximity,@function
DetermineAIActionBasedOnProximity:
    push r16
    call CalculateProximityCategoryIndexForAI
    /* Proximity leaves X pointing at ram+slot. */
    ldi r30,lo8(BirdAIActionCategoryByProximityLUT)
    ldi r31,hi8(BirdAIActionCategoryByProximityLUT)
    add r30,r24
    adc r31,r1
    lpm r16,Z
    ALOAD r22,JO_GameObjectAIMode
    ALOAD r20,JO_ObjectBirdLevelAndType
    mov r24,r16
    call GetAIActionTimerForCategory
    ASTORE r24,JO_GameObjectTimerResetValue
    mov r24,r16
    pop r16
    ret
.size DetermineAIActionBasedOnProximity,.-DetermineAIActionBasedOnProximity

.section .text.BirdAI_ReTargetOrYAdjust,"ax",@progbits
.global BirdAI_ReTargetOrYAdjust
.type BirdAI_ReTargetOrYAdjust,@function
BirdAI_ReTargetOrYAdjust:
    push r16
    mov r16,r24
    ABASE
    ALOAD r18,JO_GameObjectPreyIndex
    sbrc r18,7
    rjmp .Amissing
    ALOAD r18,JO_GameObjectAITargetDelayTimer
    tst r18
    breq .Arefresh
    dec r18
    ASTORE r18,JO_GameObjectAITargetDelayTimer
    rjmp .Aadvance
.Arefresh:
    lds r18,ram+JO_EnemyAITargetDelayBase
    ASTORE r18,JO_GameObjectAITargetDelayTimer
    call FindBestTargetForGameObject
    rjmp .Aadvance
.Amissing:
    call FindBestTargetForGameObject
    mov r24,r16
    ABASE
    ALOAD r18,JO_GameObjectPreyIndex
    sbrs r18,7
    rjmp .Aadvance
    pop r16
    jmp AdjustBirdYBasedOnAltitudeAndResetEventTimer
.Aadvance:
    mov r24,r16
    call DecrementAndProcessBirdTurnTimer
    mov r24,r16
    pop r16
    jmp DetermineAIActionBasedOnProximity
.size BirdAI_ReTargetOrYAdjust,.-BirdAI_ReTargetOrYAdjust
