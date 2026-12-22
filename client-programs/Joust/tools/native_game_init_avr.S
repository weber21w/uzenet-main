/* Cold/new-game initialization and game-over delay. No private SRAM.
 * Compact spans and original address aliases are checked by the builder. */
#include "joust_asm_offsets.h"
#include "native_wave_flags_avr.inc"
#include "native_packed_flags_avr.inc"
.macro GSET offset,reg
    JP_OFFSET \offset
    sts ram+(\offset),\reg
.endm
.macro GZSET offset,reg,base
    JP_OFFSET \offset
    .if ((\offset)-(\base))>=0 && ((\offset)-(\base))<=63
    std Z+((\offset)-(\base)),\reg
    .else
    GSET \offset,\reg
    .endif
.endm
.macro GPTR offset
    JP_OFFSET \offset
    ldi r30,lo8(ram+(.JPoffset))
    ldi r31,hi8(ram+(.JPoffset))
.endm
.macro GSTORE offset,reg
    JP_OFFSET \offset
    GPTR \offset
    add r30,r16
    adc r31,r1
    JP_STORE \reg,\offset
.endm

.section .text.ColdInit,"ax",@progbits
.global ColdInit
.type ColdInit,@function
ColdInit:
    GPTR 0
    ldi r24,lo8(JO_RAM_BYTES)
    ldi r25,((JO_RAM_BYTES+255)/256)
    call .Gzero
    sts CpuCarryFlag,r1
    GPTR JO_SFXChannel0Index
    ldi r18,JO_SFX_ChannelAvailable
    GZSET JO_SFXChannel0Index,r18,JO_SFXChannel0Index
    GZSET JO_SFXChannel1Index,r18,JO_SFXChannel0Index
    ldi r18,255
    GZSET JO_P0CurrentFire,r18,JO_SFXChannel0Index
    GZSET JO_P1CurrentFire,r18,JO_SFXChannel0Index
    GZSET JO_SWCHA,r18,JO_SFXChannel0Index
    GZSET JO_SWCHB,r18,JO_SFXChannel0Index
    GZSET JO_PlayerCount,r1,JO_SFXChannel0Index
    ldi r18,JO_Difficulty_Intermediate
    GZSET JO_Difficulty,r18,JO_SFXChannel0Index
    ldi r18,4
    GZSET JO_MaxEnemyBirdCount,r18,JO_SFXChannel0Index
    ldi r18,127
    GZSET JO_PlatformPresentBitmask,r18,JO_SFXChannel0Index
    ldi r18,1
    GZSET JO_SpawnPlatformDissolved0,r18,JO_SFXChannel0Index
    GZSET JO_SpawnPlatformDissolved1,r18,JO_SFXChannel0Index
    GZSET JO_SpawnPlatformDissolved2,r18,JO_SFXChannel0Index
    GZSET JO_SpawnPlatformDissolved3,r18,JO_SFXChannel0Index
    call ClearHudDisplayStringBuffer
    call UpdateDLWithBackgroundSprites
    call UpdateAIParametersForLevel
    call InitPlayerLivesAndBonus
    call UpdateScoreDisplay
    call UpdatePlayerLivesDisplayed
    jmp AttractModeMain
.size ColdInit,.-ColdInit

.section .text.InitializeNewGame,"ax",@progbits
.global InitializeNewGame
.type InitializeNewGame,@function
InitializeNewGame:
    /* The 36-byte ES span and 37-byte object span are adjacent. There is no
     * callback between the original clears; one checked span gives the same
     * final state before the first observable call. */
    GPTR JO_ESRoutineIndex
#if JOUST_PACKED_BIRD_FLAGS
    ldi r24,71
#else
    ldi r24,73
#endif
    ldi r25,1
    call .Gzero
#if JOUST_PACKED_BIRD_FLAGS
    GPTR JO_ObjectPackedFlags
    ld r18,Z
    andi r18,254
    st Z+,r18
    ld r18,Z
    andi r18,254
    st Z,r18
#endif
    GPTR JO_BridgeBurningWidth
    GZSET JO_Level,r1,JO_BridgeBurningWidth
    GZSET JO_GameActiveFlag,r1,JO_BridgeBurningWidth
    GZSET JO_EggsPresentCount,r1,JO_BridgeBurningWidth
    GZSET JO_EnemyBirdCount,r1,JO_BridgeBurningWidth
    GZSET JO_PterryAliveCount,r1,JO_BridgeBurningWidth
    ldi r18,1
    GZSET JO_LevelBCD,r18,JO_BridgeBurningWidth
    JW_STORE r18,JO_IsEggWave
    GZSET JO_PterryCountdownHi,r18,JO_BridgeBurningWidth
    GZSET JO_SpawnPlatformDissolved0,r18,JO_BridgeBurningWidth
    GZSET JO_SpawnPlatformDissolved1,r18,JO_BridgeBurningWidth
    GZSET JO_SpawnPlatformDissolved2,r18,JO_BridgeBurningWidth
    GZSET JO_SpawnPlatformDissolved3,r18,JO_BridgeBurningWidth
    ldi r18,255
    GZSET JO_GameEndDelayTimer,r18,JO_BridgeBurningWidth
    GZSET JO_OldPlatformPresentBitmask,r18,JO_BridgeBurningWidth
    ldi r18,16
    GZSET JO_BridgeBurningWidth,r18,JO_BridgeBurningWidth
    ldi r18,10
    GZSET JO_ESRoutineIndex+9,r18,JO_BridgeBurningWidth
    call ClearHudDisplayStringBuffer
    call UpdateDLWithBackgroundSprites
    call InitPlayerLivesAndBonus
    call UpdateScoreDisplay
    call UpdatePlayerLivesDisplayed
    push r16
    lds r16,ram+JO_PlayerCount
.Gplayer:
    ldi r18,3
    lds r19,ram+JO_DemoMode
    tst r19
    breq 1f
    ldi r18,1
1:  GSTORE JO_ObjectBirdLevelAndType,r18
    mov r24,r16
    call SpawnNewBird
    ldi r18,0x78
    tst r16
    brne 2f
    ldi r18,0x46
2:  GSTORE JO_GameObjectXCoordHi,r18
    ldi r18,0xa0
    GSTORE JO_GameObjectYCoordHi,r18
    ldi r18,JO_State_Normal
    GSTORE JO_GameObjectState,r18
    GSTORE JO_P0FireDebounce,r1
    subi r16,1
    brcc .Gplayer
    pop r16
    jmp DisplayLevelStartMsg
.size InitializeNewGame,.-InitializeNewGame

.section .text.InitPlayerLivesAndBonus,"ax",@progbits
.global InitPlayerLivesAndBonus
.type InitPlayerLivesAndBonus,@function
InitPlayerLivesAndBonus:
    ldi r18,255
    GSET JO_P0Lives+1,r18
    ldi r18,4
    GSET JO_P0Lives,r18
    lds r19,ram+JO_PlayerCount
    cpse r19,r1
    GSET JO_P0Lives+1,r18
    ldi r18,128
    GSET JO_P0ExtraLifeScore,r18
    GSET JO_P0ExtraLifeScore+1,r1
    GSET JO_P1ExtraLifeScore,r18
    GSET JO_P1ExtraLifeScore+1,r1
    ret
.size InitPlayerLivesAndBonus,.-InitPlayerLivesAndBonus

#if !JOUST_USE_7800_HSC
.section .text.ProcessGameEndingDelay,"ax",@progbits
.global ProcessGameEndingDelay
.type ProcessGameEndingDelay,@function
ProcessGameEndingDelay:
    lds r18,ram+JO_GameActiveFlag
    tst r18
    breq .Gcontinue
    lds r18,ram+JO_GameEndDelayTimer
    sbrc r18,7
    ldi r18,64
    dec r18
    GSET JO_GameEndDelayTimer,r18
    brne .Gcontinue
    call MuteAudio
    call StartGameInDemoMode
    clr r24
    ret
.Gcontinue:
    ldi r24,1
    ret
.size ProcessGameEndingDelay,.-ProcessGameEndingDelay
#endif

.section .text.joust_init_zero,"ax",@progbits
/* r24 is the byte remainder (zero means 256), r25 is ceil(bytes/256).
 * A one-byte decrement handles ordinary iterations; only block boundaries
 * touch the high counter. Both callers supply nonzero compile-time spans. */
.Gzero:
    st Z+,r1
    dec r24
    brne .Gzero
    dec r25
    brne .Gzero
    ret
