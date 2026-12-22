/* Troll AI. X is ram+object slot within internal leaf helpers.
 * Only jump needs a saved register, across the sound callback. */
#include "joust_asm_offsets.h"
#include "native_packed_flags_avr.inc"
.macro TBASE
    ldi r26,lo8(ram)
    ldi r27,hi8(ram)
    add r26,r24
    adc r27,r1
.endm
.macro TLOAD reg,offset
    JP_OFFSET \offset
    movw r30,r26
    subi r30,lo8(-(.JPoffset))
    sbci r31,hi8(-(.JPoffset))
    JP_LOAD \reg,\offset
.endm
.macro TSTORE reg,offset
    JP_OFFSET \offset
    movw r30,r26
    subi r30,lo8(-(.JPoffset))
    sbci r31,hi8(-(.JPoffset))
    JP_STORE \reg,\offset
.endm
.section .text.TrollAiLogic,"ax",@progbits
.global TrollAiLogic
.type TrollAiLogic,@function
TrollAiLogic:
    lds r18,ram+JO_Level
    cpi r18,3
    brlo .Treturn
    lds r18,ram+JO_Difficulty
    cpi r18,JO_Difficulty_Beginner
    breq .Treturn
    lds r18,ram+JO_TrollState
    tst r18
    breq .Tsearch
    sbrc r18,7
    rjmp .Tair
    cpi r18,JO_TrollState_Holding
    breq .Tholding
    lds r18,ram+JO_TrollYCoord
    inc r18
    cpi r18,0xb6
    brlo 1f
    sts ram+JO_TrollState,r1
    clr r18
1:  sts ram+JO_TrollYCoord,r18
    sts ram+JO_TrollGfxOffset,r1
.Treturn:
    ret
.Tsearch:
    ldi r24,9
1:  rcall .Tvalid
    tst r20
    brne 2f
    subi r24,1
    brcc 1b
    ret
2:  sts ram+JO_TrollTargetIndex,r24
    ldi r18,0xb6
    sts ram+JO_TrollYCoord,r18
    rjmp .Tjump
.Tholding:
    lds r24,ram+JO_TrollTargetIndex
    cpi r24,10
    brsh .Tinvalid
    TBASE
    TLOAD r18,JO_GameObjectState
    cpi r18,JO_State_Normal
    breq 1f
    TLOAD r18,JO_GameObjectAlive
    tst r18
    breq .Tinvalid
1:  rcall .TgrabY
    lds r18,ram+JO_TrollMinimumGrabYCoord
    cp r22,r18
    brlo .Tjump
    rjmp .Tgrab
.Tair:
    lds r24,ram+JO_TrollTargetIndex
    cpi r24,10
    brsh .Tinvalid
    rcall .Tvalid
    tst r20
    breq .Tinvalid
    TLOAD r18,JO_GameObjectXCoordHi
    sts ram+JO_TrollXCoord,r18
    rcall .TgrabY
    lds r19,ram+JO_TrollYCoord
    cp r22,r19
    brlo 1f
    lds r18,ram+JO_TrollMinimumGrabYCoord
    cp r22,r18
    brlo .Tjump
    rjmp .Tgrab
1:  lds r18,ram+JO_TrollMinimumGrabYCoord
    cp r19,r18
    brlo .Tgfx
    dec r19
    sts ram+JO_TrollYCoord,r19
    rjmp .Tgfx
.Tinvalid:
    ldi r18,JO_TrollState_Retreating
    sts ram+JO_TrollState,r18
    rjmp .Tgfx
.Tjump:
    TBASE
    TLOAD r18,JO_GameObjectXCoordHi
    sts ram+JO_TrollXCoord,r18
    ldi r18,JO_TrollState_Jumping
    sts ram+JO_TrollState,r18
    push r16
    mov r16,r24
    ldi r24,JO_SFX_TrollJumping
    call ScheduleSFX
    mov r24,r16
    pop r16
    rjmp .Tgfx
.Tgrab:
    /* Snapshot both velocity bytes and pull before any writes. */
    TLOAD r18,JO_GameObjectYVelocityLo
    TLOAD r19,JO_GameObjectYVelocityHi
    lds r20,ram+JO_TrollPullingVelocity
    sts ram+JO_TrollYCoord,r22
    TSTORE r1,JO_GameObjectXVelocity
    add r18,r20
    adc r19,r1
    TSTORE r18,JO_GameObjectYVelocityLo
    TSTORE r19,JO_GameObjectYVelocityHi
    lds r18,ram+JO_TrollXCoord
    TSTORE r18,JO_GameObjectXCoordHi
    /* Fall through to recompute frame using the resulting coordinates. */
.Tgfx:
    cpi r24,10
    brlo 1f
    ldi r24,9
1:  TBASE
    rcall .TgrabY
    lds r18,ram+JO_TrollYCoord
    sub r22,r18
    sbrc r22,7
    neg r22
    ldi r18,6
    cpi r22,3
    brlo 2f
    ldi r18,4
    cpi r22,6
    brlo 2f
    ldi r18,2
    cpi r22,9
    brlo 2f
    clr r18
2:  sts ram+JO_TrollGfxOffset,r18
    ret
/* Validity preserves r24 slot and X. Return r20=0/1. */
.Tvalid:
    TBASE
    clr r20
    TLOAD r18,JO_GameObjectState
    cpi r18,JO_State_Normal
    brne 2f
    TLOAD r18,JO_GameObjectAlive
    tst r18
    breq 2f
    TLOAD r18,JO_GameObjectYCoordHi
    lds r19,ram+JO_TrollMinimumTargetYCoord
    cp r18,r19
    brlo 2f
    TLOAD r18,JO_GameObjectXCoordHi
    cpi r18,0x33
    brlo 1f
    cpi r18,0xa4
    brlo 2f
1:  inc r20
2:  ret
/* r24 valid slot, X base; return wrapped grab Y in r22. */
.TgrabY:
    ldi r30,lo8(ObjectGrabYOffsetLUT)
    ldi r31,hi8(ObjectGrabYOffsetLUT)
    add r30,r24
    adc r31,r1
    lpm r22,Z
    TLOAD r18,JO_GameObjectYCoordHi
    add r22,r18
    ret
.size TrollAiLogic,.-TrollAiLogic
