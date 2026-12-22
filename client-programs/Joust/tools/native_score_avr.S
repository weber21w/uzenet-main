/* Player scoring and death. Player slots 0/1; generated packed offsets.
 * No persistent scratch. Score saves three registers; death saves Y only. */
#include "joust_asm_offsets.h"
#include "native_wave_flags_avr.inc"
#include "native_packed_flags_avr.inc"
.macro SLOAD reg,offset,index
    JP_OFFSET \offset
    ldi r30,lo8(ram+.JPoffset)
    ldi r31,hi8(ram+.JPoffset)
    add r30,\index
    adc r31,r1
    JP_LOAD \reg,\offset
.endm
.macro DLOAD reg,offset
    JP_OFFSET \offset
    movw r30,r28
    subi r30,lo8(-(.JPoffset))
    sbci r31,hi8(-(.JPoffset))
    JP_LOAD \reg,\offset
.endm
.macro DSTORE reg,offset
    JP_OFFSET \offset
    movw r30,r28
    subi r30,lo8(-(.JPoffset))
    sbci r31,hi8(-(.JPoffset))
    JP_STORE \reg,\offset
.endm
.macro DSLOT
    mov r24,r28
    subi r24,lo8(ram)
.endm
.macro SRESTORE
    pop r29
    pop r28
    pop r16
.endm
.section .text.UpdatePlayerScoreAndBonus,"ax",@progbits
.global UpdatePlayerScoreAndBonus
.type UpdatePlayerScoreAndBonus,@function
UpdatePlayerScoreAndBonus:
    SLOAD r18,JO_P0Lives,r24
    sbrc r18,7
    jmp UpdateScoreDisplay
    lds r18,ram+JO_DemoMode
    tst r18
    breq .Sactive
    jmp UpdateScoreDisplay
.Sactive:
    push r16
    push r28
    push r29
    mov r16,r24
    sts ram+JO_Temp60,r1
    ldi r28,lo8(ram+JO_P0Score)
    ldi r29,hi8(ram+JO_P0Score)
    tst r16
    breq 1f
    ldi r28,lo8(ram+JO_P1Score)
    ldi r29,hi8(ram+JO_P1Score)
1:  ldd r24,Y+2
    lds r22,ram+JO_Temp62
    clr r20
    call AddScoreBcdByteRegisters
    std Y+2,r24
    ldd r24,Y+1
    lds r22,ram+JO_Temp61
    call AddScoreBcdByteRegisters
    std Y+1,r24
    ld r24,Y
    lds r22,ram+JO_Temp60
    call AddScoreBcdByteRegisters
    st Y,r24
    adiw r28,3
    ldd r24,Y+1
    lds r22,ram+JO_Temp62
    clr r20
    call AddScoreBcdByteRegisters
    std Y+1,r24
    ld r24,Y
    lds r22,ram+JO_Temp61
    call AddScoreBcdByteRegisters
    st Y,r24
    sbrc r24,7
    rjmp .Sdone
    subi r24,128
    st Y,r24
    SLOAD r18,JO_P0Lives,r16
    cpi r18,127
    breq .Scap
    inc r18
    st Z,r18
    SRESTORE
    call UpdatePlayerLivesDisplayed
    rjmp .Sfree
.Scap:
    SRESTORE
.Sfree:
    ldi r24,JO_SFX_FreeBird
    call ScheduleSFX
    jmp UpdateScoreDisplay
.Sdone:
    SRESTORE
    jmp UpdateScoreDisplay
.size UpdatePlayerScoreAndBonus,.-UpdatePlayerScoreAndBonus

.section .text.DeadPlayerChecks,"ax",@progbits
.global DeadPlayerChecks
.type DeadPlayerChecks,@function
DeadPlayerChecks:
    JW_STORE r1,JO_LevelWasSurvived
    SLOAD r18,JO_P0EggPointLevel,r24
    st Z,r1
    SLOAD r18,JO_P0Lives,r24
    dec r18
    st Z,r18
    sbrs r18,7
    ret
    lds r18,ram+JO_DemoMode
    tst r18
    breq 1f
    ret
1:  lds r18,ram+JO_P0Lives
    lds r19,ram+JO_P0Lives+1
    cp r18,r19
    brne .Done_dead
    ldi r18,1
    sts ram+JO_GameActiveFlag,r18
    ldi r24,11
    jmp DisplayGameMessage
.Done_dead:
    subi r24,-8
    call DisplayGameMessage
    ldi r24,10
    jmp DisplayGameMessage
.size DeadPlayerChecks,.-DeadPlayerChecks

.section .text.StartPlayerDeath,"ax",@progbits
.global StartPlayerDeath
.type StartPlayerDeath,@function
StartPlayerDeath:
    push r28
    push r29
    ldi r28,lo8(ram)
    ldi r29,hi8(ram)
    add r28,r24
    adc r29,r1
    lds r18,ram+JO_PterryCountdownHi
    tst r18
    brne 1f
    ldi r18,1
    sts ram+JO_PterryCountdownHi,r18
1:  JW_STORE r1,JO_LevelWasSurvived
    sts ram+JO_Temp61,r1
    ldi r18,5
    sts ram+JO_Temp62,r18
    call UpdatePlayerScoreAndBonus
    DLOAD r18,JO_GameObjectSkidDirection
    tst r18
    breq 1f
    ldi r24,JO_SFX_Skid
    call SilenceSFXIfPlaying
1:  ldi r24,JO_SFX_BirdExplosion
    call ScheduleSFX
    DSLOT
    call DeadPlayerChecks
    DLOAD r18,JO_GameObjectState
    tst r18
    brne .Dhit
    ldi r18,JO_State_Born1
    st Z,r18
    DLOAD r18,JO_GameObjectYCoordHi
    subi r18,8
    DSTORE r18,JO_PlayerExplosionYCoord
    ldi r18,30
    DSTORE r18,JO_GameObjectCountdownLo
    rjmp .Dexplosion
.Dhit:
    ldi r18,JO_State_Hit
    st Z,r18
    DLOAD r18,JO_GameObjectYCoordHi
    DSTORE r18,JO_PlayerExplosionYCoord
    DLOAD r20,JO_ObjectBirdLevelAndType
    andi r20,3
    ldi r30,lo8(AITimerCloseDefensive_ByType)
    ldi r31,hi8(AITimerCloseDefensive_ByType)
    add r30,r20
    adc r31,r1
    lpm r18,Z
    DSTORE r18,JO_GameObjectTimerResetValue
    DSTORE r1,JO_GameObjectAlive
.Dexplosion:
    DLOAD r18,JO_GameObjectXCoordHi
    DSTORE r18,JO_PlayerExplosionXCoord
    ldi r18,22
    DSTORE r18,JO_ESRoutineIndex+5
    DSTORE r1,JO_P0DeathState
    pop r29
    pop r28
    ldi r22,10
.Dpterry:
    SLOAD r18,JO_GameObjectState,r22
    tst r18
    breq .Dpterry_next
    cpi r18,JO_PterryState_DefeatedVisual
    breq .Dpterry_next
    SLOAD r18,JO_PterryDefeatedFlag,r22
    cpi r18,1
    brne .Dpterry_next
    SLOAD r18,JO_GameObjectState,r22
    ldi r18,JO_PterryState_Leaving
    st Z,r18
    SLOAD r18,JO_GameObjectDirection,r22
    ldi r19,5
    sbrc r18,7
    ldi r19,251
    SLOAD r18,JO_GameObjectXVelocity,r22
    st Z,r19
.Dpterry_next:
    inc r22
    cpi r22,13
    brlo .Dpterry
    ret
.size StartPlayerDeath,.-StartPlayerDeath
