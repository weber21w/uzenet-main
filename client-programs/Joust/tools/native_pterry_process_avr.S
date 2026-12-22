/* Pterry platform response, defeated visual and top-level processing.
 * Callbacks may clobber pointers and change state/scratch: reread afterward. */
#include "joust_asm_offsets.h"
#include "native_packed_flags_avr.inc"
.macro RBASE
    ldi r26,lo8(ram)
    ldi r27,hi8(ram)
    add r26,r24
    adc r27,r1
.endm
.macro RLOAD reg,offset
    JP_OFFSET \offset
    movw r30,r26
    subi r30,lo8(-(.JPoffset))
    sbci r31,hi8(-(.JPoffset))
    JP_LOAD \reg,\offset
.endm
.macro RSTORE reg,offset
    JP_OFFSET \offset
    movw r30,r26
    subi r30,lo8(-(.JPoffset))
    sbci r31,hi8(-(.JPoffset))
    JP_STORE \reg,\offset
.endm
.section .text.ProcessPterryPlatformCollision,"ax",@progbits
.global ProcessPterryPlatformCollision
.type ProcessPterryPlatformCollision,@function
ProcessPterryPlatformCollision:
    push r16
    mov r16,r24
    call CheckPterryPlatformCollision
    tst r24
    brne 1f
    rjmp .Rmiss
1:  mov r18,r24
    mov r24,r16
    RBASE
    sbrc r18,7
    rjmp .Rbottom
    sbrc r18,0
    rjmp .Rright
    mov r19,r18
    andi r19,6
    brne .Rtop
    sbrc r18,3
    rjmp .Rleft
    rjmp .Rmiss
.Rbottom:
    RLOAD r18,JO_GameObjectYCoordHi
    subi r18,254
    st Z,r18
    rjmp .Rbounce
.Rright:
    ldi r18,JO_Direction_Left
    rjmp .Rreverse
.Rleft:
    ldi r18,JO_Direction_Right
.Rreverse:
    RSTORE r18,JO_GameObjectDirection
    RLOAD r18,JO_GameObjectXVelocity
    neg r18
    st Z,r18
    rjmp .Rbounce
.Rtop:
    RLOAD r18,JO_GameObjectYCoordHi
    subi r18,2
    st Z,r18
.Rbounce:
    ldi r24,JO_SFX_BirdPlatformBounce
    call ScheduleSFX
    mov r24,r16
    RBASE
    lds r18,ram+JO_Temp65
    RSTORE r18,JO_GameObjectXCoordHi
    lds r18,ram+JO_Temp66
    RSTORE r18,JO_GameObjectYCoordHi
    ldi r24,1
    pop r16
    ret
.Rmiss:
    clr r24
    pop r16
    ret
.size ProcessPterryPlatformCollision,.-ProcessPterryPlatformCollision

.section .text.RunPterryDefeatedVisual,"ax",@progbits
.global RunPterryDefeatedVisual
.type RunPterryDefeatedVisual,@function
RunPterryDefeatedVisual:
    RBASE
    RLOAD r18,JO_GameObjectXCoordLo
    dec r18
    st Z,r18
    brne 2f
    RLOAD r18,JO_GameObjectAnimationFrame
    inc r18
    st Z,r18
    RLOAD r18,JO_GameObjectYCoordLo
    dec r18
    st Z,r18
    breq 1f
    ldi r18,10
    RSTORE r18,JO_GameObjectXCoordLo
2:  ret
1:  RSTORE r1,JO_GameObjectState
    lds r18,ram+JO_PterryAliveCount
    dec r18
    sts ram+JO_PterryAliveCount,r18
    ldi r18,1
    RSTORE r18,JO_PterryDefeatedFlag
    RLOAD r18,JO_GameObjectYCoordHi
    sts ram+JO_TempPterryCoordY,r18
    RLOAD r18,JO_GameObjectXCoordHi
    sts ram+JO_TempPterryCoordX,r18
    ldi r18,3
    sts ram+JO_TempPterryScoreValue,r18
    jmp CreateScorePopupAtObjectLocation
.size RunPterryDefeatedVisual,.-RunPterryDefeatedVisual

.section .text.RunPterryProcessing,"ax",@progbits
.global RunPterryProcessing
.type RunPterryProcessing,@function
RunPterryProcessing:
    push r16
    mov r16,r24
    RBASE
    RLOAD r18,JO_GameObjectState
    tst r18
    brne 1f
    rjmp .Rdone
1:  cpi r18,JO_PterryState_DefeatedVisual
    brne 2f
    call RunPterryDefeatedVisual
    rjmp .Rsprite
2:  call ProcessPterryPlatformCollision
    mov r24,r16
    call UpdateAirborneObjectPhysics
    mov r24,r16
    RBASE
    RLOAD r18,JO_GameObjectState
    cpi r18,JO_PterryState_Leaving
    brne .Rnot_leaving
    call SetPterryVelocityForChargingScreen
    mov r24,r16
    call AdjustBirdYBasedOnAltitude
    mov r22,r24
    mov r24,r16
    call UpdatePterryTargetingAndVerticalVelocity
    rjmp .Rsprite
.Rnot_leaving:
    cpi r18,JO_PterryState_Normal
    brne .Rother
    RLOAD r18,JO_GameObjectChargingTimer
    tst r18
    breq .Rstart_charge
    dec r18
    st Z,r18
    call ProcessPterryAIAndAnimation
    rjmp .Rsprite
.Rstart_charge:
    ldi r24,JO_SFX_PterryCharging
    call ScheduleSFX
    mov r24,r16
    RBASE
    ldi r18,JO_PterryState_Charging
    RSTORE r18,JO_GameObjectState
    ldi r18,2
    RSTORE r18,JO_GameObjectAnimationFrame
    ldi r18,3
    RSTORE r18,JO_GameObjectAnimationCounter
    RSTORE r1,JO_GameObjectYVelocityHi
    RSTORE r1,JO_GameObjectYVelocityLo
    ldi r18,90
    RSTORE r18,JO_GameObjectChargingTimer
    call SetPterryVelocityForChargingScreen
    rjmp .Rsprite
.Rother:
    RLOAD r18,JO_GameObjectChargingTimer
    tst r18
    brne 3f
    ldi r18,JO_PterryState_Normal
    RSTORE r18,JO_GameObjectState
    ldi r18,250
    RSTORE r18,JO_GameObjectChargingTimer
    call SetPterryNormalVelocity
    rjmp .Rsprite
3:  dec r18
    st Z,r18
.Rsprite:
    mov r24,r16
    pop r16
    jmp Video_AddSpriteStub
.Rdone:
    pop r16
    ret
.size RunPterryProcessing,.-RunPterryProcessing
