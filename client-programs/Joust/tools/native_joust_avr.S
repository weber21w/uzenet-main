/* Bird slots 0..9. Horizontal response, joust outcomes and egg conversion.
 * Scoring, death, sound and popup endpoints are called through their public ABI. */
#include "joust_asm_offsets.h"
#include "native_wave_flags_avr.inc"
#include "native_packed_flags_avr.inc"
.macro OLOAD reg,offset,index
    JP_OFFSET \offset
    ldi r30,lo8(ram+.JPoffset)
    ldi r31,hi8(ram+.JPoffset)
    add r30,\index
    adc r31,r1
    JP_LOAD \reg,\offset
.endm
.macro OTABLE reg,table,index
    ldi r30,lo8(\table)
    ldi r31,hi8(\table)
    add r30,\index
    adc r31,r1
    lpm \reg,Z
.endm
.macro OSTORE reg,offset,base
    JP_OFFSET \offset
    movw r30,\base
    subi r30,lo8(-.JPoffset)
    sbci r31,hi8(-.JPoffset)
    JP_STORE \reg,\offset
.endm
.macro OREAD reg,offset,base
    JP_OFFSET \offset
    movw r30,\base
    subi r30,lo8(-.JPoffset)
    sbci r31,hi8(-.JPoffset)
    JP_LOAD \reg,\offset
.endm
.macro OHORIZONTAL base
    OREAD r18,JO_GameObjectXVelocity,\base
    tst r18
    breq 99f
    com r18
    sbrc r18,7
    subi r18,-2
    st Z,r18
99:
.endm
.section .text.BirdsHaveBounced,"ax",@progbits
.global BirdsHaveBounced
.type BirdsHaveBounced,@function
BirdsHaveBounced:
    lds r18,ram+JO_TempCollisionOverlap
    cpi r18,7
    brlo .Ohorizontal
    jmp VerticalBirdBounce
.Ohorizontal:
    ldi r26,lo8(ram)
    ldi r27,hi8(ram)
    movw r20,r26
    add r26,r24
    adc r27,r1
    add r20,r22
    adc r21,r1
    OREAD r18,JO_GameObjectXCoordHi,r26
    OREAD r19,JO_GameObjectXCoordHi,r20
    cp r18,r19
    brsh .Ox_right
    ldi r23,JO_Direction_Right
    rjmp .Oseparate
.Ox_right:
    ldi r23,JO_Direction_Left
.Oseparate:
    OSTORE r23,JO_GameObjectDirection,r20
    OREAD r18,JO_GameObjectXCoordHi,r20
    add r18,r23
    st Z,r18
    neg r23
    OSTORE r23,JO_GameObjectDirection,r26
    OREAD r18,JO_GameObjectXCoordHi,r26
    add r18,r23
    st Z,r18
    OHORIZONTAL r26
    OHORIZONTAL r20
    OREAD r18,JO_GameObjectInAir,r20
    tst r18
    breq .Obounce_done
    lds r18,ram+JO_TempCollisionOverlap
    cpi r18,3
    brlo .Obounce_done
    jmp VerticalBirdBounce
.Obounce_done:
    ret
.size BirdsHaveBounced,.-BirdsHaveBounced

.section .text.BirdsAtSameHeight,"ax",@progbits
.global BirdsAtSameHeight
.type BirdsAtSameHeight,@function
BirdsAtSameHeight:
    push r24
    push r22
    ldi r24,JO_SFX_BirdBirdBounce
    call ScheduleSFX
    pop r22
    pop r24
    jmp BirdsHaveBounced
.size BirdsAtSameHeight,.-BirdsAtSameHeight

.macro ORESTORE
    pop r15
    pop r14
    pop r17
    pop r16
.endm
.section .text.HandlePlayerAndBirdCollision,"ax",@progbits
.global HandlePlayerAndBirdCollision
.type HandlePlayerAndBirdCollision,@function
HandlePlayerAndBirdCollision:
    push r16
    push r17
    push r14
    push r15
    mov r16,r24
    mov r17,r22
    OLOAD r18,JO_GameObjectYCoordHi,r16
    OLOAD r19,JO_GameObjectYCoordHi,r17
    cp r18,r19
    brne .Ojoust
    ORESTORE
    jmp BirdsAtSameHeight
.Ojoust:
    ldi r24,JO_SFX_BirdExplosion
    call ScheduleSFX
    cpi r16,2
    brlo 1f
    rjmp .Ochoose
1:  cpi r17,2
    brlo 1f
    rjmp .Ochoose
1:  JW_STORE r1,JO_PlayersWereATeam
    JW_LOAD r18,JO_PlayerWasGladiator
    tst r18
    ldi r19,2
    breq 1f
    ldi r19,3
1:  sts ram+JO_Temp61,r19
    sts ram+JO_Temp62,r1
    OLOAD r18,JO_GameObjectYCoordHi,r16
    OLOAD r19,JO_GameObjectYCoordHi,r17
    mov r24,r17
    cp r18,r19
    brsh 1f
    mov r24,r16
1:  call UpdatePlayerScoreAndBonus
    JW_LOAD r18,JO_PlayerWasGladiator
    tst r18
    breq .Ochoose
    JW_STORE r1,JO_PlayerWasGladiator
    OLOAD r18,JO_GameObjectYCoordHi,r17
    subi r18,-4
    sts ram+JO_Temp5E,r18
    OLOAD r18,JO_GameObjectXCoordHi,r17
    subi r18,-14
    sts ram+JO_Temp5F,r18
    ldi r18,5
    sts ram+JO_Temp60,r18
    call CreateScorePopupAtObjectLocation
.Ochoose:
    OLOAD r18,JO_GameObjectYCoordHi,r16
    OLOAD r19,JO_GameObjectYCoordHi,r17
    mov r14,r16
    mov r15,r17
    cp r18,r19
    brsh 1f
    mov r14,r17
    mov r15,r16
1:  mov r24,r14
    cpi r24,2
    brsh .Oenemy_loses
    call StartPlayerDeath
    rjmp .Ofinish
.Oenemy_loses:
    call ConvertKilledBirdToEgg
    mov r24,r15
    cpi r24,2
    brsh .Ofinish
    OLOAD r20,JO_ObjectBirdLevelAndType,r14
    clr r18
    ldi r19,5
    cpi r20,3
    brsh .Oscore
    ldi r19,0x50
    tst r20
    breq .Oscore
    ldi r18,1
    cpi r20,1
    brne .Oscore
    clr r19
.Oscore:
    sts ram+JO_Temp61,r18
    sts ram+JO_Temp62,r19
    call UpdatePlayerScoreAndBonus
.Ofinish:
    mov r24,r16
    mov r22,r17
    ORESTORE
    jmp BirdsHaveBounced
.size HandlePlayerAndBirdCollision,.-HandlePlayerAndBirdCollision

.section .text.ConvertKilledBirdToEgg,"ax",@progbits
.global ConvertKilledBirdToEgg
.type ConvertKilledBirdToEgg,@function
ConvertKilledBirdToEgg:
    push r28
    push r29
    ldi r28,lo8(ram)
    ldi r29,hi8(ram)
    add r28,r24
    adc r29,r1
    OREAD r18,JO_GameObjectSkidDirection,r28
    tst r18
    breq 1f
    ldi r24,JO_SFX_Skid
    call SilenceSFXIfPlaying
1:  ldi r24,JO_SFX_BirdExplosion
    call ScheduleSFX
    OSTORE r1,JO_GameObjectAlive,r28
    ldi r18,JO_State_Hit
    OSTORE r18,JO_GameObjectState,r28
    OREAD r20,JO_ObjectBirdLevelAndType,r28
    OTABLE r18,AITimerCloseDefensive_ByType,r20
    OSTORE r18,JO_GameObjectTimerResetValue,r28
    lds r18,ram+JO_EggsPresentCount
    inc r18
    sts ram+JO_EggsPresentCount,r18
    ldi r22,13
.Oegg_search:
    OLOAD r18,JO_GameObjectState,r22
    tst r18
    breq .Oegg_found
    inc r22
    cpi r22,25
    brlo .Oegg_search
    ldi r22,24
.Oegg_found:
    ldi r26,lo8(ram)
    ldi r27,hi8(ram)
    add r26,r22
    adc r27,r1
    ldi r18,JO_EggState_Egg
    OSTORE r18,JO_GameObjectState,r26
    ldi r18,1
    OSTORE r18,JO_GameObjectInAir,r26
    OSTORE r18,JO_GameObjectDirection,r26
    OREAD r18,JO_GameObjectXVelocity,r28
    OSTORE r18,JO_GameObjectXVelocity,r26
    OREAD r18,JO_GameObjectYVelocityLo,r28
    OSTORE r18,JO_GameObjectYVelocityLo,r26
    OREAD r18,JO_GameObjectYVelocityHi,r28
    OSTORE r18,JO_GameObjectYVelocityHi,r26
    OREAD r18,JO_GameObjectYCoordLo,r28
    OSTORE r18,JO_GameObjectYCoordLo,r26
    OREAD r18,JO_GameObjectYCoordHi,r28
    subi r18,-11
    OSTORE r18,JO_GameObjectYCoordHi,r26
    OREAD r18,JO_GameObjectXCoordLo,r28
    OSTORE r18,JO_GameObjectXCoordLo,r26
    OREAD r18,JO_GameObjectXCoordHi,r28
    OSTORE r18,JO_GameObjectXCoordHi,r26
    cpi r20,3
    brlo 1f
    ldi r20,2
1:  OTABLE r18,NextEnemyBirdLevel,r20
    OSTORE r18,JO_ObjectBirdLevelAndType,r26
    OSTORE r1,JO_ObjectWiggleAnimation,r26
    pop r29
    pop r28
    ret
.size ConvertKilledBirdToEgg,.-ConvertKilledBirdToEgg
