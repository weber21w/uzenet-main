/* Bird slots 0..9: platform response and bounce. Keep scratch results,
 * callback ordering and the ROM's byte-wise ceiling reflection.
 * Y = ram+slot; two saved registers, plus collision byte across bounce SFX. */
#include "joust_asm_offsets.h"
#include "native_packed_flags_avr.inc"
.macro LBASE
    push r28
    push r29
    ldi r28,lo8(ram)
    ldi r29,hi8(ram)
    add r28,r24
    adc r29,r1
.endm
.macro LLOAD reg,offset
    JP_OFFSET \offset
    movw r30,r28
    subi r30,lo8(-.JPoffset)
    sbci r31,hi8(-.JPoffset)
    JP_LOAD \reg,\offset
.endm
.macro LSTORE reg,offset
    JP_OFFSET \offset
    movw r30,r28
    subi r30,lo8(-.JPoffset)
    sbci r31,hi8(-.JPoffset)
    JP_STORE \reg,\offset
.endm
.macro LSLOT
    mov r24,r28
    subi r24,lo8(ram)
.endm
.section .text.ProcessBirdPlatformInteraction,"ax",@progbits
.global ProcessBirdPlatformInteraction
.type ProcessBirdPlatformInteraction,@function
ProcessBirdPlatformInteraction:
    LBASE
    LLOAD r18,JO_GameObjectInAir
    tst r18
    breq 1f
    rjmp .Lair
1:
    call CheckIfBirdNearPlatformEdge
    lds r18,ram+JO_Temp60
    tst r18
    brne .Lground_support
    LLOAD r18,JO_GameObjectSkidDirection
    tst r18
    breq .Lair_check
    LSLOT
    call ClearSkidStateAndSound
.Lair_check:
    LLOAD r18,JO_GameObjectInAir
    tst r18
    brne .Lair
    rjmp .Lunsupported
.Lground_support:
    LSLOT
    call SelectCollisionPointsAndCheckPlatform
    cpi r24,8
    breq 1f
    rjmp .Ldone
1:  LLOAD r18,JO_GameObjectXCoordHi
    inc r18
    st Z,r18
    ldi r24,JO_SFX_BirdPlatformBounce
    call ScheduleSFX
    LLOAD r18,JO_GameObjectXVelocity
    neg r18
    st Z,r18
    LLOAD r18,JO_GameObjectDirection
    neg r18
    JP_STORE r18,JO_GameObjectDirection
    LLOAD r18,JO_GameObjectSkidDirection
    neg r18
    JP_STORE r18,JO_GameObjectSkidDirection
    rjmp .Ldone
.Lair:
    LSLOT
    call SelectCollisionPointsAndCheckPlatform
    tst r24
    brne .Lcollision
    LSTORE r1,JO_GameObjectPlatformSkipState
    rjmp .Lunsupported
.Lcollision:
    sbrs r24,7
    rjmp .Lside
    LLOAD r18,JO_GameObjectPlatformSkipState
    tst r18
    breq .Lland
    rjmp .Lunsupported
.Lland:
    ldi r18,2
    LSTORE r18,JO_GameObjectAnimationFrame
    LSTORE r1,JO_GameObjectInAir
    LSTORE r1,JO_GameObjectYVelocityHi
    LSTORE r1,JO_GameObjectYVelocityLo
    LLOAD r18,JO_GameObjectXVelocity
    tst r18
    brne 1f
    rjmp .Lcorrect
1:
    ldi r19,JO_Direction_Right
    sbrc r18,7
    ldi r19,JO_Direction_Left
    LSTORE r19,JO_GameObjectDirection
    rjmp .Lcorrect
.Lside:
    andi r24,9
    breq .Lunsupported
    LSLOT
    call CheckForShallowPlatformCollision
    tst r24
    breq .Lside_miss
    mov r22,r24
    rjmp .Lbounce
.Lside_miss:
    LLOAD r18,JO_GameObjectYCoordHi
    cpi r18,0x92
    brsh .Lunsupported
    ldi r18,1
    LSTORE r18,JO_GameObjectPlatformSkipState
.Lunsupported:
    ldi r18,1
    LSTORE r18,JO_GameObjectInAir
    LLOAD r18,JO_GameObjectYCoordHi
    cpi r18,JO_TOP_SCREEN_Y_BOUNDARY
    brsh .Lshallow
    LLOAD r18,JO_GameObjectYVelocityHi
    sbrs r18,7
    rjmp .Ldone
    com r18
    st Z,r18
    LLOAD r18,JO_GameObjectYVelocityLo
    neg r18
    st Z,r18
    rjmp .Ldone
.Lshallow:
    LSLOT
    call CheckForShallowPlatformCollision
    tst r24
    breq .Ldone
    mov r22,r24
    rjmp .Lbounce
.Lcorrect:
    lds r18,ram+JO_Temp65
    LSTORE r18,JO_GameObjectXCoordHi
    lds r18,ram+JO_Temp66
    LSTORE r18,JO_GameObjectYCoordHi
.Ldone:
    pop r29
    pop r28
    ret
.size ProcessBirdPlatformInteraction,.-ProcessBirdPlatformInteraction

.section .text.ProcessBirdPlatformBounce,"ax",@progbits
.global ProcessBirdPlatformBounce
.type ProcessBirdPlatformBounce,@function
ProcessBirdPlatformBounce:
    LBASE
.Lbounce:
    push r22
    ldi r24,JO_SFX_BirdPlatformBounce
    call ScheduleSFX
    pop r22
    sbrs r22,7
    rjmp .Lbounce_side
    ldi r18,128
    LSTORE r18,JO_GameObjectYVelocityLo
    ldi r18,255
    LSTORE r18,JO_GameObjectYVelocityHi
    rjmp .Lcorrect
.Lbounce_side:
    sbrs r22,0
    rjmp .Lbounce_vertical
    LLOAD r18,JO_GameObjectXVelocity
    tst r18
    brne 1f
    rjmp .Lcorrect
1:
    sbrc r18,7
    rjmp .Lcorrect
    neg r18
    asr r18
    st Z,r18
    rjmp .Lhit_timer
.Lbounce_vertical:
    andi r22,6
    breq .Lbounce_right
    ldi r18,0x50
    LSTORE r18,JO_GameObjectYVelocityLo
    LSTORE r1,JO_GameObjectYVelocityHi
    rjmp .Lcorrect
.Lbounce_right:
    LLOAD r18,JO_GameObjectXVelocity
    sbrs r18,7
    rjmp .Lcorrect
    neg r18
    lsr r18
    st Z,r18
.Lhit_timer:
    LLOAD r18,JO_GameObjectState
    cpi r18,JO_State_Hit
    breq 1f
    rjmp .Ldone
1:
    LLOAD r20,JO_ObjectBirdLevelAndType
    ldi r18,255
    cpi r20,5
    brsh .Ltimer_store
    ldi r30,lo8(AITimerDistantPassive_Or_ApproachAggressive_ByType)
    ldi r31,hi8(AITimerDistantPassive_Or_ApproachAggressive_ByType)
    add r30,r20
    adc r31,r1
    lpm r18,Z
.Ltimer_store:
    LSTORE r18,JO_GameObjectTimerResetValue
    LSTORE r18,JO_GameObjectEventTimer1
    rjmp .Ldone
.size ProcessBirdPlatformBounce,.-ProcessBirdPlatformBounce
