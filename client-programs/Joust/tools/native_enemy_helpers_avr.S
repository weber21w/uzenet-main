/* Enemy timer, altitude and proximity helpers. Byte wrapping and explicit
 * 6502 carry follow the portable C oracle. No persistent scratch allocation. */
#include "joust_asm_offsets.h"
#include "native_packed_flags_avr.inc"
.macro EBASE
    ldi r26,lo8(ram)
    ldi r27,hi8(ram)
    add r26,r24
    adc r27,r1
.endm
.macro ELOAD reg,offset
    JP_OFFSET \offset
    movw r30,r26
    subi r30,lo8(-(.JPoffset))
    sbci r31,hi8(-(.JPoffset))
    JP_LOAD \reg,\offset
.endm
.macro ESTORE reg,offset
    JP_OFFSET \offset
    movw r30,r26
    subi r30,lo8(-(.JPoffset))
    sbci r31,hi8(-(.JPoffset))
    JP_STORE \reg,\offset
.endm
.macro ETABLE reg,table,index
    ldi r30,lo8(\table)
    ldi r31,hi8(\table)
    add r30,\index
    adc r31,r1
    lpm \reg,Z
.endm
.section .text.SetBirdRandomTurnTimers,"ax",@progbits
.global SetBirdRandomTurnTimers
.type SetBirdRandomTurnTimers,@function
SetBirdRandomTurnTimers:
    push r16
    push r28
    push r29
    EBASE
    movw r28,r26
    ldi r18,1
    add r22,r18
    clr r24
    adc r24,r1
    ESTORE r22,JO_GameObjectDirection
    ELOAD r16,JO_GameObjectTurnTimerIndex
    call ReturnRandInAWithCarry
    andi r24,JO_BIRD_TURN_RANDOM_LOW_MASK
    ETABLE r18,TurnCheckTimerValuesLoLUT,r16
    add r24,r18
    clr r18
    adc r18,r1
    sts CpuCarryFlag,r18
    movw r26,r28
    ESTORE r24,JO_GameObjectTurnCheckTimerLo
    ETABLE r18,TurnCheckTimerValuesHiLUT,r16
    ESTORE r18,JO_GameObjectTurnCheckTimerHi
    pop r29
    pop r28
    pop r16
    ret
.size SetBirdRandomTurnTimers,.-SetBirdRandomTurnTimers

.section .text.DecrementAndProcessBirdTurnTimer,"ax",@progbits
.global DecrementAndProcessBirdTurnTimer
.type DecrementAndProcessBirdTurnTimer,@function
DecrementAndProcessBirdTurnTimer:
    EBASE
    ELOAD r18,JO_GameObjectTurnCheckTimerLo
    dec r18
    ESTORE r18,JO_GameObjectTurnCheckTimerLo
    ELOAD r19,JO_GameObjectTurnCheckTimerHi
    sbrc r19,7
    rjmp .Eturn
    cpi r18,255
    brne 1f
    dec r19
1:  ESTORE r19,JO_GameObjectTurnCheckTimerHi
    sbrs r19,7
    ret
.Eturn:
    ELOAD r22,JO_GameObjectDirection
    com r22
    jmp SetBirdRandomTurnTimers
.size DecrementAndProcessBirdTurnTimer,.-DecrementAndProcessBirdTurnTimer

.section .text.AdjustBirdYBasedOnAltitude,"ax",@progbits
.global AdjustBirdYBasedOnAltitude
.type AdjustBirdYBasedOnAltitude,@function
AdjustBirdYBasedOnAltitude:
    EBASE
    ELOAD r20,JO_ObjectBirdLevelAndType
    ELOAD r18,JO_GameObjectYCoordHi
    mov r21,r18
    subi r21,JO_BIRD_ALTITUDE_LOW_BAND_Y
    sbrc r21,7
    neg r21
    cpi r21,JO_BIRD_ALTITUDE_BAND_SNAP_THRESHOLD
    brlo .Eclose
    mov r22,r18
    subi r22,JO_BIRD_ALTITUDE_MID_BAND_Y
    sbrc r22,7
    neg r22
    cpi r22,JO_BIRD_ALTITUDE_BAND_SNAP_THRESHOLD
    brlo .Eclose
    mov r23,r18
    subi r23,JO_BIRD_ALTITUDE_HIGH_BAND_Y
    sbrc r23,7
    neg r23
    cpi r23,JO_BIRD_ALTITUDE_BAND_SNAP_THRESHOLD
    brlo .Eclose
    cp r23,r22
    brsh .Emid
    cp r23,r21
    brsh .Emid
    cpi r18,JO_BIRD_ALTITUDE_HIGH_BAND_Y
    rjmp .Eside
.Emid:
    cp r22,r21
    brsh .Elow
    cpi r18,JO_BIRD_ALTITUDE_MID_BAND_Y
    rjmp .Eside
.Elow:
    cpi r18,JO_BIRD_ALTITUDE_LOW_BAND_Y
.Eside:
    brlo .Eengage
    ETABLE r24,AITimerApproachPassive_ByType,r20
    ret
.Eengage:
    ETABLE r24,AITimerEngagePassive_ByType,r20
    ret
.Eclose:
    ETABLE r24,AITimerCloseDefensive_ByType,r20
    ret
.size AdjustBirdYBasedOnAltitude,.-AdjustBirdYBasedOnAltitude

.section .text.AdjustBirdYBasedOnAltitudeAndResetEventTimer,"ax",@progbits
.global AdjustBirdYBasedOnAltitudeAndResetEventTimer
.type AdjustBirdYBasedOnAltitudeAndResetEventTimer,@function
AdjustBirdYBasedOnAltitudeAndResetEventTimer:
    call AdjustBirdYBasedOnAltitude
    /* Altitude selection preserves the slot base in X. */
    ESTORE r24,JO_GameObjectTimerResetValue
    ret
.size AdjustBirdYBasedOnAltitudeAndResetEventTimer,.-AdjustBirdYBasedOnAltitudeAndResetEventTimer

.section .text.CalculateProximityCategoryIndexForAI,"ax",@progbits
.global CalculateProximityCategoryIndexForAI
.type CalculateProximityCategoryIndexForAI,@function
CalculateProximityCategoryIndexForAI:
    EBASE
    ELOAD r20,JO_GameObjectPreyIndex
    ELOAD r18,JO_GameObjectYCoordHi
    ldi r21,JO_AI_PROXIMITY_OBJECT_TOP_PROBE_SUBTRAHEND
    ldi r22,JO_AI_PROXIMITY_OBJECT_BAND_HEIGHT
    cpi r20,JO_AI_PROXIMITY_EGG_OR_RIDER_FIRST_SLOT
    brlo 1f
    ldi r21,JO_AI_PROXIMITY_EGG_RIDER_TOP_PROBE_SUBTRAHEND
    ldi r22,JO_AI_PROXIMITY_EGG_RIDER_BAND_HEIGHT
1:  sub r18,r21
    ldi r30,lo8(ram+JO_GameObjectYCoordHi)
    ldi r31,hi8(ram+JO_GameObjectYCoordHi)
    add r30,r20
    adc r31,r1
    ld r19,Z
    ldi r24,JO_AI_PROXIMITY_BASE_TARGET_BELOW
    cp r18,r19
    brlo 3f
    sub r18,r22
    ldi r24,JO_AI_PROXIMITY_BASE_TARGET_ABOVE
    cp r18,r19
    brsh 3f
    ldi r24,JO_AI_PROXIMITY_BASE_TARGET_LEVEL
3:  sts ram+JO_Temp5E,r24
    ELOAD r18,JO_GameObjectYVelocityHi
    inc r24
    tst r18
    breq 4f
    cpi r18,255
    breq 4f
    inc r24
4:  ret
.size CalculateProximityCategoryIndexForAI,.-CalculateProximityCategoryIndexForAI
