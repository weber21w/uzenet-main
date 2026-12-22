/* Pterry target/animation paths. Shared search needs a Temp60-preserving
 * adapter; the pterry C search never clears that scratch byte. */
#include "joust_asm_offsets.h"
#include "native_packed_flags_avr.inc"
.macro QBASE
    ldi r26,lo8(ram)
    ldi r27,hi8(ram)
    add r26,r24
    adc r27,r1
.endm
.macro QLOAD reg,offset
    JP_OFFSET \offset
    movw r30,r26
    subi r30,lo8(-(.JPoffset))
    sbci r31,hi8(-(.JPoffset))
    JP_LOAD \reg,\offset
.endm
.macro QSTORE reg,offset
    JP_OFFSET \offset
    movw r30,r26
    subi r30,lo8(-(.JPoffset))
    sbci r31,hi8(-(.JPoffset))
    JP_STORE \reg,\offset
.endm
.section .text.PterryFindBestTarget,"ax",@progbits
.global PterryFindBestTarget
.type PterryFindBestTarget,@function
PterryFindBestTarget:
    push r16
    lds r16,ram+JO_Temp60
    call FindBestTargetForGameObject
    sts ram+JO_Temp60,r16
    pop r16
    ret
.size PterryFindBestTarget,.-PterryFindBestTarget

.section .text.SetPterryNormalVelocity,"ax",@progbits
.global SetPterryNormalVelocity
.type SetPterryNormalVelocity,@function
SetPterryNormalVelocity:
    QBASE
    QLOAD r18,JO_GameObjectDirection
    ldi r19,3
    sbrc r18,7
    ldi r19,253
    QSTORE r19,JO_GameObjectXVelocity
    ret
.size SetPterryNormalVelocity,.-SetPterryNormalVelocity

.section .text.SetPterryVelocityForChargingScreen,"ax",@progbits
.global SetPterryVelocityForChargingScreen
.type SetPterryVelocityForChargingScreen,@function
SetPterryVelocityForChargingScreen:
    QBASE
    QLOAD r18,JO_GameObjectDirection
    ldi r19,5
    sbrc r18,7
    ldi r19,251
    QSTORE r19,JO_GameObjectXVelocity
    ret
.size SetPterryVelocityForChargingScreen,.-SetPterryVelocityForChargingScreen

.section .text.UpdatePterryTargetingAndVerticalVelocity,"ax",@progbits
.global UpdatePterryTargetingAndVerticalVelocity
.type UpdatePterryTargetingAndVerticalVelocity,@function
UpdatePterryTargetingAndVerticalVelocity:
    QBASE
    QSTORE r22,JO_GameObjectYVelocityHi
    QLOAD r18,JO_GameObjectAnimationDelay
    tst r18
    breq 1f
    dec r18
    st Z,r18
    ret
1:  QLOAD r18,JO_GameObjectAnimationCounter
    andi r18,3
    ldi r30,lo8(PterryFrameIndexAdjustmentLUT)
    ldi r31,hi8(PterryFrameIndexAdjustmentLUT)
    add r30,r18
    adc r31,r1
    lpm r18,Z
    QLOAD r19,JO_GameObjectAnimationFrame
    add r19,r18
    st Z,r19
    QLOAD r18,JO_GameObjectAnimationCounter
    dec r18
    st Z,r18
    sbrc r18,7
    ldi r18,3
    st Z,r18
    ldi r18,4
    QSTORE r18,JO_GameObjectAnimationDelay
    ret
.size UpdatePterryTargetingAndVerticalVelocity,.-UpdatePterryTargetingAndVerticalVelocity

.section .text.ProcessPterryAIAndAnimation,"ax",@progbits
.global ProcessPterryAIAndAnimation
.type ProcessPterryAIAndAnimation,@function
ProcessPterryAIAndAnimation:
    push r16
    mov r16,r24
    QBASE
    QLOAD r18,JO_GameObjectAITimerLo
    tst r18
    breq 1f
    dec r18
    st Z,r18
    ldi r22,0
    rjmp .Qtail
1:  ldi r18,2
    st Z,r18
    call PterryFindBestTarget
    mov r24,r16
    QBASE
    QLOAD r20,JO_GameObjectPreyIndex
    sbrs r20,7
    rjmp .Qprey
    call AdjustBirdYBasedOnAltitude
    mov r22,r24
    rjmp .Qtail
.Qprey:
    ldi r30,lo8(ram+JO_GameObjectYCoordHi)
    ldi r31,hi8(ram+JO_GameObjectYCoordHi)
    add r30,r20
    adc r31,r1
    ld r18,Z
    subi r18,254
    QLOAD r19,JO_GameObjectYCoordHi
    ldi r22,1
    cp r18,r19
    brsh .Qtail
    inc r18
    ldi r22,255
    cp r18,r19
    brlo .Qtail
    ldi r22,0
.Qtail:
    mov r24,r16
    pop r16
    jmp UpdatePterryTargetingAndVerticalVelocity
.size ProcessPterryAIAndAnimation,.-ProcessPterryAIAndAnimation
