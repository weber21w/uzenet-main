/* Wave completion, bonus dispatch and initialization. No permanent SRAM.
 * Callback-visible state and fresh reads follow the portable C order. */
#include "joust_asm_offsets.h"
#include "native_wave_flags_avr.inc"
.section .text.SetAnyPterrysToLeaving,"ax",@progbits
.global SetAnyPterrysToLeaving
.type SetAnyPterrysToLeaving,@function
SetAnyPterrysToLeaving:
    ldi r18,12
    sts ram+JO_PterryCountdownHi,r18
    ldi r30,lo8(ram+JO_GameObjectState+12)
    ldi r31,hi8(ram+JO_GameObjectState+12)
    ldi r19,3
    ldi r20,JO_PterryState_Leaving
1:  ld r18,Z
    tst r18
    breq 2f
    cpi r18,JO_PterryState_DefeatedVisual
    breq 2f
    st Z,r20
2:  sbiw r30,1
    dec r19
    brne 1b
    ret
.size SetAnyPterrysToLeaving,.-SetAnyPterrysToLeaving

.section .text.AwardEndOfWaveBonuses,"ax",@progbits
.global AwardEndOfWaveBonuses
.type AwardEndOfWaveBonuses,@function
AwardEndOfWaveBonuses:
    JW_LOAD r18,JO_GladiatorWaveFlag
    tst r18
    breq .Wteam
    ldi r24,0x0e
    JW_LOAD r18,JO_PlayerWasGladiator
    tst r18
    breq 1f
    ldi r24,0x12
1:  call DisplayGameMessage
    JW_STORE r1,JO_PlayerWasGladiator
    JW_STORE r1,JO_GladiatorWaveFlag
    rjmp .Wpoints
.Wteam:
    JW_LOAD r18,JO_TeamWaveFlag
    tst r18
    breq .Wsurvival
    JW_LOAD r18,JO_PlayersWereATeam
    tst r18
    breq 1f
    rcall .Wloadbonus
    clr r24
    call UpdatePlayerScoreAndBonus
    ldi r24,1
    call UpdatePlayerScoreAndBonus
1:  ldi r24,0x11
    JW_LOAD r18,JO_PlayersWereATeam
    tst r18
    breq .Wresult
    ldi r24,0x0d
    rjmp .Wresult
.Wsurvival:
    JW_LOAD r18,JO_SurvivalWaveFlag
    tst r18
    breq .Wreturn
    JW_LOAD r18,JO_LevelWasSurvived
    tst r18
    breq 1f
    rcall .Wloadbonus
    clr r24
    call UpdatePlayerScoreAndBonus
1:  ldi r24,0x10
    JW_LOAD r18,JO_LevelWasSurvived
    tst r18
    breq .Wresult
    ldi r24,0x0c
.Wresult:
    call DisplayGameMessage
.Wpoints:
    ldi r24,0x0f
    jmp DisplayGameMessage
.Wreturn:
    ret
.Wloadbonus:
    ldi r18,0x10
    sts ram+JO_ESRoutineIndex+12,r18
    ldi r18,3
    sts ram+JO_Temp61,r18
    sts ram+JO_Temp62,r1
    ret
.size AwardEndOfWaveBonuses,.-AwardEndOfWaveBonuses

.section .text.DisplayLevelStartMsg,"ax",@progbits
.global DisplayLevelStartMsg
.type DisplayLevelStartMsg,@function
DisplayLevelStartMsg:
    call UpdateAIParametersForLevel
    call SetupWaveForCurrentLevel
    call UpdateScoreDisplay
    call UpdatePlayerLivesDisplayed
    call SetAnyPterrysToLeaving
    clr r24
    jmp DisplayGameMessage
.size DisplayLevelStartMsg,.-DisplayLevelStartMsg

.section .text.SetupNextLevel,"ax",@progbits
.global SetupNextLevel
.type SetupNextLevel,@function
SetupNextLevel:
    lds r18,ram+JO_GameActiveFlag
    tst r18
    breq 1f
    ret
1:  call SetAnyPterrysToLeaving
    call AwardEndOfWaveBonuses
    lds r20,ram+JO_Level
    inc r20
    sbrc r20,7
    rjmp .Wlevel
    cpi r20,0x28
    brlo .Wlevel
    ldi r20,0x20
.Wlevel:
    sts ram+JO_Level,r20
    lds r18,ram+JO_LevelBCD
    tst r18
    breq .Wintro
    inc r18
    mov r19,r18
    andi r19,15
    cpi r19,10
    brlo 1f
    subi r18,250
1:  cpi r18,0xa0
    brlo 2f
    subi r18,160
2:  sts ram+JO_LevelBCD,r18
.Wintro:
    cpi r20,1
    brne 1f
    ldi r18,0x0c
    sts ram+JO_ESRoutineIndex+10,r18
    rjmp .Wtransition
1:  cpi r20,2
    brne .Wtransition
    ldi r18,0x0e
    sts ram+JO_ESRoutineIndex+11,r18
.Wtransition:
    lds r18,ram+JO_ESRoutineIndex+12
    tst r18
    brne 1f
    ldi r18,0x10
    sts ram+JO_ESRoutineIndex+12,r18
1:  ret
.size SetupNextLevel,.-SetupNextLevel

.section .text.InitializeWave,"ax",@progbits
.global InitializeWave
.type InitializeWave,@function
InitializeWave:
    sts ram+JO_P0EggPointLevel,r1
    sts ram+JO_P1EggPointLevel,r1
    call UpdatePterryRespawnTimer
    lds r18,ram+JO_PterryCountdownHi
    .irp n,0,1,2,3
#if !JOUST_PACKED_BIRD_FLAGS
    sts ram+JO_UnusedPlayerStateArray+\n,r18
#endif
    sts ram+JO_TempSpawnUnsafeCounter+\n,r18
    .endr
    ldi r18,1
    sts ram+JO_PterryAgressionFlag,r18
    sts ram+JO_PterryAgressionFlag+1,r18
    sts ram+JO_PterryAgressionFlag+2,r18
    JW_LOAD r18,JO_IsEggWave
    tst r18
    breq 1f
    ret
1:  sts ram+JO_EggsPresentCount,r1
    lds r18,ram+JO_MaxActiveEnemyIndex
    inc r18
    sts ram+JO_EnemyBirdCount,r18
    push r16
    lds r16,ram+JO_MaxActiveEnemyIndex
.Wspawn:
    ldi r30,lo8(ram+JO_EnemyBirdTypesForLevel)
    ldi r31,hi8(ram+JO_EnemyBirdTypesForLevel)
    add r30,r16
    adc r31,r1
    ld r18,Z
    mov r24,r16
    subi r24,254
    ldi r30,lo8(ram+JO_ObjectBirdLevelAndType)
    ldi r31,hi8(ram+JO_ObjectBirdLevelAndType)
    add r30,r24
    adc r31,r1
    st Z,r18
    call SpawnNewBird
    subi r16,1
    brcc .Wspawn
    pop r16
    JW_LOAD r18,JO_PterryWave
    tst r18
    breq 2f
    ldi r18,5
    sts ram+JO_PterryCountdownLo,r18
    sts ram+JO_PterryCountdownHi,r1
    ldi r18,2
    sts ram+JO_PterryAgressionFlag,r18
    lds r19,ram+JO_Level
    cpi r19,15
    brlo 2f
    sts ram+JO_PterryAgressionFlag+1,r18
2:  ret
.size InitializeWave,.-InitializeWave
