/* Frame control flow, ordinary AVR ABI. Gate callbacks may clobber all
 * caller registers and change game state. Read each result exactly once. */
.section .text.Frame,"ax",@progbits
.global Frame
.type Frame,@function
Frame:
    call NmiProcessNormalGame
    call FrontendFrameGate
    tst r24
    breq .Lframe_done
    call ProcessGameEndingDelay
    tst r24
    breq .Lframe_done
    call UpdateAllGameObjects
    call ESRoutineScheduler
    call ManageMessageTimers
    call DisplayRoutineInit
    jmp CommitRenderListToDisplayLists
.Lframe_done:
    ret
.size Frame,.-Frame

/* Attract play uses the original wave-20 classification and enemy types.
 * DemoMode selects AI for both player slots and suppresses score recording.
 * Initialization clears object/event state before any enemy is spawned. */
#include "joust_asm_offsets.h"
.section .text.JoustFrontend_StartDemo,"ax",@progbits
.global JoustFrontend_StartDemo
.type JoustFrontend_StartDemo,@function
JoustFrontend_StartDemo:
    ldi r24,1
    sts ram+JO_PlayerCount,r24
    sts ram+JO_DemoMode,r24
    call ClearScores
    call InitializeNewGame
    ldi r24,19
    sts ram+JO_Level,r24
    ldi r24,0x20
    sts ram+JO_LevelBCD,r24
    call DisplayLevelStartMsg
    sts ram+JO_ESRoutineIndex+9,r1
    sts ram+JO_ESRoutineIndex+17,r1
    call InitializeWave
    lds r24,ram+JO_TimerHi
    subi r24,-6
    sts ram+JO_DemoTimer,r24
    lds r24,ram+JO_TimerLo
    sts ram+JO_GamePacingTimer,r24
    ldi r24,5
    sts joust_frontend_mode,r24
    ret
.size JoustFrontend_StartDemo,.-JoustFrontend_StartDemo

#ifdef JOUST_ASM_CORE_GLUE
/* Native video owns VRAM; emulate only the gameplay display-list shadow. */
.section .text.DisplayRoutineInit,"ax",@progbits
.global DisplayRoutineInit
.type DisplayRoutineInit,@function
DisplayRoutineInit:
    ldi r24,1
    sts ram+JO_RenderListDirty,r24
    ret
.size DisplayRoutineInit,.-DisplayRoutineInit

.section .text.CommitRenderListToDisplayLists,"ax",@progbits
.global CommitRenderListToDisplayLists
.type CommitRenderListToDisplayLists,@function
CommitRenderListToDisplayLists:
    lds r24,ram+JO_RenderListDirty
    tst r24
    breq 1f
    call ProcessScorePopups
    sts ram+JO_RenderListDirty,r1
1:  ret
.size CommitRenderListToDisplayLists,.-CommitRenderListToDisplayLists

.section .text.Video_AddSpriteStub,"ax",@progbits
.global Video_AddSpriteStub
.type Video_AddSpriteStub,@function
Video_AddSpriteStub:
    ret
.size Video_AddSpriteStub,.-Video_AddSpriteStub
#endif
