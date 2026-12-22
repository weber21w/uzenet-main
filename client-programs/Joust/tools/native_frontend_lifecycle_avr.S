/* Menu transitions and two-seat initialization. Ordinary AVR ABI. */
#include "joust_asm_offsets.h"
.section .text.JoustFrontendRecordScore,"ax",@progbits
.global JoustFrontendRecordScore
.type JoustFrontendRecordScore,@function
JoustFrontendRecordScore:
    lds r18,ram+JO_DemoMode
    tst r18
    brne .Lrecord_none
    lds r18,joust_frontend_mode
    subi r18,2
    cpi r18,2
    brsh .Lrecord_none
#if WITH_UZENET
    push r16
    mov r16,r24
    call JoustScores_Observe
    mov r24,r16
    pop r16
#endif
    jmp JoustLocalScores_Record
.Lrecord_none:
    clr r24
    ret
.size JoustFrontendRecordScore,.-JoustFrontendRecordScore

.section .text.ClearScores,"ax",@progbits
.global ClearScores
.type ClearScores,@function
ClearScores:
    sts ram+JO_P0Score,r1
    sts ram+JO_P0Score+1,r1
    sts ram+JO_P0Score+2,r1
    sts ram+JO_P1Score,r1
    sts ram+JO_P1Score+1,r1
    sts ram+JO_P1Score+2,r1
    ret
.size ClearScores,.-ClearScores

.section .text.DisplayGameOptions,"ax",@progbits
.global DisplayGameOptions
.global AttractModeMain
.type DisplayGameOptions,@function
AttractModeMain:
DisplayGameOptions:
    push r16
    ldi r24,3
    call JoustFrontendRecordScore
    mov r16,r24
    lds r24,joust_title_option
    andi r24,3
    sts joust_title_option,r24
    sts joust_frontend_mode,r1
    sts ram+JO_DemoMode,r1
    lds r24,ram+JO_TimerHi
    subi r24,-3
    sts ram+JO_MenuResetTimer,r24
    sts joust_pressed,r1
    sts joust_pressed+1,r1
    ldi r24,28
    sts ram+JO_TitleColorIndex,r24
    ldi r24,4
    sts ram+JO_TitleColorChangeCountdown,r24
    sts ram+JO_MenuJoyDebounceTimer,r1
    tst r16
    breq .Loptions_done
#if WITH_UZENET
    call JoustNet_Playing
    tst r24
    brne .Loptions_done
#endif
    sts ram+JO_PrevPausedState,r16
    pop r16
    jmp JoustScoreNextInitials
.Loptions_done:
    pop r16
    ret
.size DisplayGameOptions,.-DisplayGameOptions

.section .text.StartNewGameFromMenu,"ax",@progbits
.global StartNewGameFromMenu
.type StartNewGameFromMenu,@function
StartNewGameFromMenu:
    sts ram+JO_DemoMode,r1
    call ClearScores
    call InitializeNewGame
    lds r24,ram+JO_TimerLo
    sts ram+JO_GamePacingTimer,r24
    ldi r24,2
    sts joust_frontend_mode,r24
#if WITH_UZENET
    jmp JoustScores_LocalBegin
#else
    ret
#endif
.size StartNewGameFromMenu,.-StartNewGameFromMenu

.section .text.StartGameInDemoMode,"ax",@progbits
.global StartGameInDemoMode
.type StartGameInDemoMode,@function
StartGameInDemoMode:
#if WITH_UZENET
    call JoustNet_Playing
    tst r24
    breq .Ldemo_options
    lds r24,ram+JO_PlayerCount
    tst r24
    brne 1f
    ldi r24,1
    call JoustFrontendRecordScore
    jmp StartNewGameFromMenu
1:  call JoustNet_End
#endif
.Ldemo_options:
    jmp DisplayGameOptions
.size StartGameInDemoMode,.-StartGameInDemoMode

.section .text.JoustFrontendEnterPlayer,"ax",@progbits
.global JoustFrontendEnterPlayer
.type JoustFrontendEnterPlayer,@function
JoustFrontendEnterPlayer:
    /* All callers supply seat zero or one. Keep the seat through callbacks. */
    push r16
    mov r16,r24
    subi r24,-1
    call JoustFrontendRecordScore
    ldi r24,1
    sts ram+JO_PlayerCount,r24
    ldi r30,lo8(ram+JO_P0Lives)
    ldi r31,hi8(ram+JO_P0Lives)
    add r30,r16
    adc r31,r1
    ldi r24,4
    st Z,r24
    ldi r30,lo8(ram+JO_P0DeathState)
    ldi r31,hi8(ram+JO_P0DeathState)
    add r30,r16
    adc r31,r1
    st Z,r1
    /* Scores and bonus thresholds share a five-byte seat stride. */
    mov r18,r16
    lsl r18
    lsl r18
    add r18,r16
    ldi r30,lo8(ram+JO_P0Score)
    ldi r31,hi8(ram+JO_P0Score)
    add r30,r18
    adc r31,r1
    st Z+,r1
    st Z+,r1
    st Z+,r1
    ldi r24,128
    st Z+,r24
    st Z,r1
    ldi r30,lo8(ram+JO_ObjectBirdLevelAndType)
    ldi r31,hi8(ram+JO_ObjectBirdLevelAndType)
    add r30,r16
    adc r31,r1
    ldi r24,3
    st Z,r24
    mov r24,r16
    call SpawnNewBird
    ldi r30,lo8(ram+JO_P0FireDebounce)
    ldi r31,hi8(ram+JO_P0FireDebounce)
    add r30,r16
    adc r31,r1
    st Z,r1
    call UpdateScoreDisplay
    pop r16
    jmp UpdatePlayerLivesDisplayed
.size JoustFrontendEnterPlayer,.-JoustFrontendEnterPlayer

.section .text.JoustFrontend_JoinPlayer2,"ax",@progbits
.global JoustFrontend_JoinPlayer2
.type JoustFrontend_JoinPlayer2,@function
JoustFrontend_JoinPlayer2:
#if WITH_UZENET
    lds r24,joust_frontend_mode
    cpi r24,3
    brne 1f
    call JoustNet_Phase
    cpi r24,15
    brne 1f
    lds r24,ram+JO_MenuResetTimer
    sts ram+JO_TimerLo,r24
    lds r24,ram+JO_MenuSelectDebounceTimer
    sts ram+JO_TimerHi,r24
    ldi r24,2
    sts joust_frontend_mode,r24
1:
#endif
    lds r24,joust_frontend_mode
    cpi r24,2
    breq 2f
    cpi r24,7
    brne .Ljoin_no
2:
#if WITH_UZENET
    call JoustNet_Playing
    tst r24
    breq 3f
    call JoustNet_Phase
    cpi r24,15
    brne .Ljoin_no
3:
#endif
    lds r24,ram+JO_PlayerCount
    tst r24
    brne .Ljoin_no
    lds r24,ram+JO_GameActiveFlag
    tst r24
    brne .Ljoin_no
    lds r24,ram+JO_P0Lives
    sbrc r24,7
    rjmp .Ljoin_no
    ldi r24,1
    call JoustFrontendEnterPlayer
    ldi r24,1
    ret
.Ljoin_no:
    clr r24
    ret
.size JoustFrontend_JoinPlayer2,.-JoustFrontend_JoinPlayer2
