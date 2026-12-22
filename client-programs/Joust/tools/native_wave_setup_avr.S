/* Wave classification, original packed enemy tables and platform transitions.
 * Platform checks retain a mask snapshot but reread callback-visible RAM. */
#include "joust_asm_offsets.h"
#include "native_wave_flags_avr.inc"
.macro WFLASH dest,table,index
    ldi r30,lo8(\table)
    ldi r31,hi8(\table)
    add r30,\index
    adc r31,r1
    lpm \dest,Z
.endm
.section .text.BuildPlatformPresentBitmask,"ax",@progbits
.global BuildPlatformPresentBitmask
.type BuildPlatformPresentBitmask,@function
BuildPlatformPresentBitmask:
    ldi r18,0x38
    sbrc r24,3
    ori r18,0x40
    sbrc r24,1
    ori r18,4
    sbrc r24,0
    ori r18,3
    mov r24,r18
    ret
.size BuildPlatformPresentBitmask,.-BuildPlatformPresentBitmask

/* Original write order: Y, X, palette/width, graphic. Old mask is fresh for
 * each platform; scheduling follows sound, and final old mask copies RAM. */
.macro WPLATFORM bit,gfx,xcoord,palette,yvalue,xvalue,pvalue,gvalue,slot,routine
    sbrs r16,\bit
    rjmp .Wabsent\@
    lds r18,ram+JO_OldPlatformPresentBitmask
    sbrc r18,\bit
    rjmp .Wdone\@
    ldi r18,\yvalue
    sts ram+\gfx+2,r18
    ldi r18,\xvalue
    sts ram+\xcoord,r18
    ldi r18,\pvalue
    sts ram+\palette,r18
    ldi r18,\gvalue
    sts ram+\gfx,r18
    rjmp .Wdone\@
.Wabsent\@:
    lds r18,ram+JO_OldPlatformPresentBitmask
    sbrs r18,\bit
    rjmp .Wdone\@
    ldi r24,JO_SFX_PlatformDissolve
    call ScheduleSFX
    ldi r18,\routine
    sts ram+JO_ESRoutineIndex+\slot,r18
.Wdone\@:
.endm
.section .text.SetupPlatformsForWave,"ax",@progbits
.global SetupPlatformsForWave
.type SetupPlatformsForWave,@function
SetupPlatformsForWave:
    push r16
    lds r24,ram+JO_PlatformsInLevel
    call BuildPlatformPresentBitmask
    mov r16,r24
    lds r18,ram+JO_PlatformsInLevel
    andi r18,2
    sts ram+JO_SpawnPlatformDissolved3,r18
    sts ram+JO_PlatformPresentBitmask,r16
    WPLATFORM 6,JO_Platform0GfxLo,JO_Platform0XCoordinate,JO_Platform0PaletteWidth,0xc0,0x37,0x17,0x17,16,0x3e
    WPLATFORM 2,JO_Platform4GfxLo,JO_Platform4XCoordinate,JO_Platform4PaletteWidth,0xa8,0x2e,0x14,0xaa,14,0x1c
    WPLATFORM 1,JO_Platform56GfxLo,JO_Platform5XCoordinate,JO_Platform56PaletteWidth,0xa0,0,0x1b,0xfb,15,0x2d
    lds r18,ram+JO_PlatformPresentBitmask
    sts ram+JO_OldPlatformPresentBitmask,r18
    pop r16
    ret
.size SetupPlatformsForWave,.-SetupPlatformsForWave

.section .text.SetupWaveForCurrentLevel,"ax",@progbits
.global SetupWaveForCurrentLevel
.type SetupWaveForCurrentLevel,@function
SetupWaveForCurrentLevel:
    push r16
    JW_RESET r18
    lds r16,ram+JO_Level
    mov r18,r16
    andi r18,3
    brne .Wnormal
    JW_LOAD r18,JO_IsEggWave
    tst r18
    brne .Wnormal
    ldi r18,1
    JW_STORE r18,JO_IsEggWave
    ldi r24,3
    call DisplayGameMessage
    ldi r18,15
    sts ram+JO_PlatformsInLevel,r18
    mov r22,r16
    lsr r22
    lsr r22
    cpi r22,10
    brlo 1f
    ldi r22,9
1:  WFLASH r18,MaxEnemyBirdCountLUT,r22
    sts ram+JO_MaxEnemyBirdCount,r18
    WFLASH r18,EggWaveEnemyTypeLUT,r22
    sts ram+JO_EggWaveEnemyType,r18
    dec r16
    sts ram+JO_Level,r16
    rjmp .Wfinish
.Wnormal:
    JW_STORE r1,JO_IsEggWave
    mov r18,r16
    cpi r16,4
    brlo .Wplayers
    andi r18,3
    cpi r18,2
    brne .Wplayers
    lds r19,ram+JO_Difficulty
    tst r19
    breq .Wplayers
    ldi r19,1
    JW_STORE r19,JO_PterryWave
    ldi r24,5
    rjmp .Wmessage
.Wplayers:
    lds r19,ram+JO_P0Lives
    sbrc r19,7
    rjmp .Wsolo
    lds r19,ram+JO_P0Lives+1
    sbrc r19,7
    rjmp .Wsolo
    ldi r19,1
    cpi r18,1
    brne 1f
    JW_STORE r19,JO_PlayersWereATeam
    JW_STORE r19,JO_TeamWaveFlag
    ldi r24,7
    rjmp .Wmessage
1:  cpi r18,3
    brne .Wmessage_done
    JW_STORE r19,JO_PlayerWasGladiator
    JW_STORE r19,JO_GladiatorWaveFlag
    ldi r24,4
    rjmp .Wmessage
.Wsolo:
    cpi r18,1
    brne .Wmessage_done
    ldi r19,1
    JW_STORE r19,JO_LevelWasSurvived
    JW_STORE r19,JO_SurvivalWaveFlag
    ldi r24,6
.Wmessage:
    call DisplayGameMessage
.Wmessage_done:
    ldi r18,8
    sts ram+JO_MaxEnemyBirdCount,r18
    lds r22,ram+JO_Level
    cpi r22,40
    brlo 1f
    ldi r22,39
1:  WFLASH r18,PlatformsInLevelLUT,r22
    sts ram+JO_PlatformsInLevel,r18
    lds r23,ram+JO_Difficulty
    cpi r23,JO_Difficulty_Expert+1
    brlo 1f
    ldi r23,JO_Difficulty_Expert
1:  lsl r23
    lsl r23
    add r23,r22
    ldi r26,lo8(ram+JO_EnemyBirdTypesForLevel)
    ldi r27,hi8(ram+JO_EnemyBirdTypesForLevel)
    WFLASH r18,EnemyWaveDataLUT_A,r23
    rcall .Wpopulate
    WFLASH r18,EnemyWaveDataLUT_B,r23
    rcall .Wpopulate
    ldi r22,7
1:  ld r18,-X
    cpi r18,3
    brne 2f
    dec r22
    rjmp 1b
2:  sts ram+JO_MaxActiveEnemyIndex,r22
.Wfinish:
    ldi r18,0x14
    sts ram+JO_ESRoutineIndex+17,r18
    sts ram+JO_PlatformPresentBitmask,r1
    pop r16
    jmp SetupPlatformsForWave
/* The two original ROM banks always contain at least one active slot;
 * the builder verifies that invariant for every clamped table index. */
.Wpopulate:
    ldi r19,4
1:  mov r20,r18
    swap r20
    lsr r20
    lsr r20
    andi r20,3
    st X+,r20
    lsl r18
    lsl r18
    dec r19
    brne 1b
    ret
.size SetupWaveForCurrentLevel,.-SetupWaveForCurrentLevel
