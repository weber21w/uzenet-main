/* Menu/state pacing gate. Ordinary AVR ABI; r16/r17 retain each seat's edges
 * across callbacks. Each state is re-read at the same boundary as the C model. */
#include "joust_asm_offsets.h"
.macro gate_eq dest
    brne 99f
    rjmp \dest
99:
.endm
.macro gate_ne dest
    breq 99f
    rjmp \dest
99:
.endm
.macro gate_playing
#if WITH_UZENET
    call JoustNet_Playing
#else
    clr r24
#endif
.endm
.macro gate_clear_option
    lds r24,joust_title_option
    andi r24,3
    sts joust_title_option,r24
.endm
.section .text.FrontendFrameGate,"ax",@progbits
.global FrontendFrameGate
.type FrontendFrameGate,@function
FrontendFrameGate:
    push r16
    push r17
    lds r16,joust_pressed
    lds r17,joust_pressed+1
    sts joust_pressed,r1
    sts joust_pressed+1,r1
#if WITH_UZENET
    call JoustNet_Phase
    cpi r24,11
    brne 1f
    ldi r24,4
    sts joust_frontend_mode,r24
1:
#endif
    lds r24,joust_frontend_mode
    cpi r24,9
    brne 1f
    mov r24,r16
    or r24,r17
    call JoustScoreEntryInput
    rjmp .Lgate_false
1:  cpi r24,5
    brne 2f
    mov r24,r16
    or r24,r17
    gate_ne .Lgate_options
    lds r24,ram+JO_TimerHi
    lds r25,ram+JO_DemoTimer
    cp r24,r25
    gate_eq .Lgate_options
    rjmp .Lgate_after_screens
2:  tst r24
    gate_eq .Lgate_title
    cpi r24,6
    brne .Lgate_after_screens
    mov r24,r16
    or r24,r17
    gate_ne .Lgate_options
    lds r24,ram+JO_TimerHi
    lds r25,ram+JO_MenuResetTimer
    cp r24,r25
    gate_ne .Lgate_false
    call JoustFrontend_StartDemo
    rjmp .Lgate_false
.Lgate_after_screens:
#if JOUST_ONLINE_LEADERBOARD_UI
    lds r24,joust_frontend_mode
    cpi r24,8
    brne .Lgate_lobby_check
    mov r24,r16
    andi r24,160
    breq 1f
#if WITH_UZENET
    call JoustScores_Close
#endif
    rjmp .Lgate_options
1:  lds r24,ram+JO_MenuSelectDebounceTimer
    sbrc r16,2
    subi r24,-7
    sbrc r16,3
    inc r24
    mov r25,r16
    andi r25,12
    breq 2f
    andi r24,7
2:  lds r25,ram+JO_MenuSelectDebounceTimer
    cp r24,r25
    gate_eq .Lgate_false
    sts ram+JO_MenuSelectDebounceTimer,r24
    subi r24,-16
#if WITH_UZENET
    call JoustScores_Board
#endif
    rjmp .Lgate_false
#endif
.Lgate_lobby_check:
    lds r24,joust_frontend_mode
    cpi r24,1
    breq .Lgate_lobby
    cpi r24,4
    breq .Lgate_lobby
    cpi r24,7
    gate_eq .Lgate_wait
    cpi r24,2
    gate_ne .Lgate_network_quit
    lds r24,ram+JO_GameActiveFlag
    tst r24
    gate_ne .Lgate_network_quit
    sbrs r16,4
    rjmp 1f
    lds r24,ram+JO_P0Lives
    sbrs r24,7
    rjmp 1f
    lds r24,ram+JO_P0Lives+1
    sbrc r24,7
    rjmp 1f
    clr r24
    call JoustFrontendEnterPlayer
1:  sbrs r17,4
    rjmp .Lgate_network_quit
    lds r24,ram+JO_P0Lives+1
    sbrs r24,7
    rjmp .Lgate_network_quit
    lds r24,ram+JO_P0Lives
    sbrc r24,7
    rjmp .Lgate_network_quit
    ldi r24,1
    call JoustFrontendEnterPlayer
    rjmp .Lgate_network_quit
.Lgate_lobby:
    sbrc r16,5
    rjmp .Lgate_stop
    cpi r24,4
    brne 1f
    sbrc r16,4
    rjmp .Lgate_stop
1:
#if WITH_UZENET
    call JoustNet_Phase
    cpi r24,3
    gate_ne .Lgate_false
    call JoustNet_Seed
    mov r16,r24
    eor r16,r25
    lds r17,ram+JO_Difficulty
    call ColdInit
    sts ram+JO_Difficulty,r17
    sts ram+JO_IncrementingRandSeed,r16
    call JoustNet_Players
    sts ram+JO_PlayerCount,r24
    call StartNewGameFromMenu
    ldi r24,255
    sts ram+JO_MenuJoyDebounceTimer,r24
    ldi r24,7
    sts joust_frontend_mode,r24
    call JoustNet_Begin
#endif
    rjmp .Lgate_false
.Lgate_wait:
    or r16,r17
    sbrc r16,5
    rjmp .Lgate_end
    lds r24,ram+JO_MenuJoyDebounceTimer
    lds r25,ram+JO_PlayerCount
    tst r25
    breq 2f
    cpi r24,255
    brne 1f
    ldi r24,61
1:  dec r24
    rjmp 3f
2:  sbrc r16,6
    clr r24
3:  sts ram+JO_MenuJoyDebounceTimer,r24
    tst r24
    gate_ne .Lgate_false
    ldi r24,2
    sts joust_frontend_mode,r24
    gate_clear_option
    lds r24,ram+JO_TimerLo
    sts ram+JO_GamePacingTimer,r24
    rjmp .Lgate_false
.Lgate_network_quit:
#if WITH_UZENET
    gate_playing
    tst r24
    breq 2f
    or r16,r17
    lds r24,joust_buttons
    andi r24,192
    cpi r24,192
    gate_eq .Lgate_end
    lds r24,joust_buttons+1
    andi r24,192
    cpi r24,192
    gate_eq .Lgate_end
2:
#endif
    lds r24,joust_frontend_mode
    cpi r24,5
    gate_eq .Lgate_pacing
    cpi r24,3
    breq .Lgate_pause
#if WITH_UZENET
    gate_playing
    tst r24
    brne 3f
#endif
    mov r24,r17
    andi r24,112
    breq 1f
    call JoustFrontend_JoinPlayer2
1:  sbrc r16,7
    rjmp .Lgate_options
3:  sbrs r16,6
    rjmp .Lgate_pacing
    lds r24,ram+JO_TimerLo
    sts ram+JO_MenuResetTimer,r24
    lds r24,ram+JO_TimerHi
    sts ram+JO_MenuSelectDebounceTimer,r24
    gate_clear_option
    ldi r24,3
    sts joust_frontend_mode,r24
    rjmp .Lgate_false
.Lgate_pause:
    mov r24,r16
    andi r24,3
    breq 1f
    lds r24,joust_title_option
    ldi r25,128
    eor r24,r25
    sts joust_title_option,r24
1:  sbrs r16,4
    rjmp 2f
    lds r24,joust_title_option
    sbrs r24,7
    rjmp 2f
#if WITH_UZENET
    gate_playing
    tst r24
    gate_eq .Lgate_options
    rjmp .Lgate_end
#else
    rjmp .Lgate_options
#endif
2:  mov r24,r16
    andi r24,112
    gate_eq .Lgate_false
    lds r24,ram+JO_MenuResetTimer
    sts ram+JO_TimerLo,r24
    lds r24,ram+JO_MenuSelectDebounceTimer
    sts ram+JO_TimerHi,r24
    gate_clear_option
    ldi r24,2
    sts joust_frontend_mode,r24
    rjmp .Lgate_false
.Lgate_pacing:
    lds r24,ram+JO_TimerLo
    lds r25,ram+JO_GamePacingTimer
    mov r18,r24
    sub r18,r25
    cpi r18,2
    brlo .Lgate_false
    sts ram+JO_GamePacingTimer,r24
    ldi r24,1
    rjmp .Lgate_return
.Lgate_stop:
#if WITH_UZENET
    call JoustNet_Stop
#endif
    rjmp .Lgate_options
.Lgate_end:
#if WITH_UZENET
    call JoustNet_End
#endif
.Lgate_options:
    call DisplayGameOptions
.Lgate_false:
    clr r24
.Lgate_return:
    pop r17
    pop r16
    ret
.Lgate_title:
    lds r24,ram+JO_MenuJoyDebounceTimer
    inc r24
    sts ram+JO_MenuJoyDebounceTimer,r24
    lds r24,ram+JO_TitleColorChangeCountdown
    dec r24
    brpl 2f
    lds r24,ram+JO_TitleColorIndex
    tst r24
    brne 1f
    ldi r24,29
1:  dec r24
    sts ram+JO_TitleColorIndex,r24
    ldi r24,4
2:  sts ram+JO_TitleColorChangeCountdown,r24
    sbrc r16,7
    rjmp .Lgate_scores
    lds r24,ram+JO_TimerHi
    tst r16
    breq 3f
    subi r24,-3
    sts ram+JO_MenuResetTimer,r24
    rjmp 4f
3:  lds r25,ram+JO_MenuResetTimer
    cp r24,r25
    breq .Lgate_scores
4:  lds r24,joust_title_option
    sbrs r16,1
    rjmp 6f
    cpi r24,2
    brne 5f
    ldi r24,255
5:  inc r24
    sts joust_title_option,r24
6:  sbrs r16,0
    rjmp 8f
    tst r24
    brne 7f
    ldi r24,3
7:  dec r24
    sts joust_title_option,r24
8:  lds r24,ram+JO_Difficulty
    sbrs r16,2
    rjmp 9f
    subi r24,-3
    andi r24,3
    sts ram+JO_Difficulty,r24
9:  sbrs r16,3
    rjmp 10f
    inc r24
    andi r24,3
    sts ram+JO_Difficulty,r24
10: mov r24,r16
    andi r24,80
    gate_eq .Lgate_false
    lds r24,joust_title_option
    cpi r24,2
    breq 11f
    sts ram+JO_PlayerCount,r24
    call StartNewGameFromMenu
    rjmp .Lgate_false
11:
#if WITH_UZENET
    call JoustNet_Start
    ldi r24,1
#else
    ldi r24,4
#endif
    sts joust_frontend_mode,r24
    rjmp .Lgate_false
.Lgate_scores:
    call JoustLocalScores_Load
    ldi r24,6
    sts joust_frontend_mode,r24
    lds r24,ram+JO_TimerHi
    subi r24,-3
    sts ram+JO_MenuResetTimer,r24
    rjmp .Lgate_false
.size FrontendFrameGate,.-FrontendFrameGate

