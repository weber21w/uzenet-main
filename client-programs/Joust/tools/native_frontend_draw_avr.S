/* Generic tile-callback menu painter. Callback ABI: context r25:r24,
 * x r22, y r20, tile r18. No persistent SRAM or RAM-tile allocation. */
#include "joust_asm_offsets.h"
.macro menu_text label,x,y
    ldi r18,lo8(\label)
    ldi r19,hi8(\label)
    ldi r22,\x
    ldi r20,\y
    rcall .Lmenu_text
.endm
.macro menu_eq target
    brne 99f
    rjmp \target
99:
.endm
.section .text.JoustNativeDrawFrontend,"ax",@progbits
.global JoustNativeDrawFrontend
.type JoustNativeDrawFrontend,@function
JoustNativeDrawFrontend:
    ldi r24,lo8(pm(JoustPutBackgroundTile))
    ldi r25,hi8(pm(JoustPutBackgroundTile))
    jmp JoustFrontend_Draw
.size JoustNativeDrawFrontend,.-JoustNativeDrawFrontend

.section .text.JoustFrontend_Draw,"ax",@progbits
.global JoustFrontend_Draw
.type JoustFrontend_Draw,@function
JoustFrontend_Draw:
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    movw r28,r24
    lds r24,joust_frontend_mode
    cpi r24,6
    menu_eq .Lmenu_scores
    cpi r24,9
    menu_eq .Lmenu_scores
#if WITH_UZENET && JOUST_ONLINE_LEADERBOARD_UI
    cpi r24,8
    brne 1f
    movw r24,r28
    call JoustFrontend_DrawOnline
    rjmp .Lmenu_done
1:
#endif
    cpi r24,2
    menu_eq .Lmenu_game
    cpi r24,5
    brne 1f
    menu_text .Ms_demo,8,2
    rjmp .Lmenu_done
1:  mov r25,r24
    andi r25,3
    cpi r25,3
    menu_eq .Lmenu_pause_wait
    tst r24
    menu_eq .Lmenu_title
    rjmp .Lmenu_connection
.Lmenu_game:
#if WITH_UZENET
    call JoustNet_Stalled
    tst r24
    breq .Lmenu_done
    call JoustNet_Status
    cpi r24,8
    ldi r18,lo8(.Ms_input)
    ldi r19,hi8(.Ms_input)
    brne 1f
    ldi r18,lo8(.Ms_reconnect)
    ldi r19,hi8(.Ms_reconnect)
1:  ldi r22,3
    ldi r20,11
    rcall .Lmenu_text
#endif
.Lmenu_done:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    ret
.Lmenu_title:
    menu_text .Ms_one,5,9
    menu_text .Ms_two,5,11
    menu_text .Ms_net,5,13
    lds r20,joust_title_option
    lsl r20
    subi r20,-9
    ldi r22,3
    ldi r18,1
    rcall .Lmenu_tile
    ldi r20,18
    rcall .Lmenu_skill
    rjmp .Lmenu_done
.Lmenu_pause_wait:
    cpi r24,7
    brne .Lmenu_pause
    menu_text .Ms_net,7,3
    lds r24,ram+JO_PlayerCount
    tst r24
    ldi r18,lo8(.Ms_player)
    ldi r19,hi8(.Ms_player)
    breq 1f
    ldi r18,lo8(.Ms_ready)
    ldi r19,hi8(.Ms_ready)
1:  ldi r22,2
    ldi r20,6
    rcall .Lmenu_text
    menu_text .Ms_start,3,12
    menu_text .Ms_late,5,13
    menu_text .Ms_cancel,6,18
    rjmp .Lmenu_names
.Lmenu_pause:
    menu_text .Ms_paused,7,9
    menu_text .Ms_back,8,11
    menu_text .Ms_quit,8,13
    ldi r20,11
    lds r24,joust_title_option
    sbrc r24,7
    ldi r20,13
    ldi r22,6
    ldi r18,1
    rcall .Lmenu_tile
.Lmenu_names:
#if WITH_UZENET
    call JoustNet_Playing
    tst r24
    breq .Lmenu_names_done
    clr r16
.Lmenu_seat:
    lds r24,joust_frontend_mode
    cpi r24,7
    brne 1f
    lds r25,ram+JO_PlayerCount
    cp r25,r16
    brlo .Lmenu_names_done
1:  ldi r17,16
    cpi r24,7
    brne 2f
    ldi r17,8
2:  add r17,r16
    add r17,r16
    ldi r18,lo8(.Ms_p1)
    ldi r19,hi8(.Ms_p1)
    tst r16
    breq 3f
    ldi r18,lo8(.Ms_p2)
    ldi r19,hi8(.Ms_p2)
3:  ldi r22,2
    mov r20,r17
    rcall .Lmenu_text
    mov r24,r16
    call JoustNet_Name
    movw r14,r24
    clr r12
.Lmenu_name_char:
    movw r30,r14
    ld r24,Z+
    movw r14,r30
    call JoustFrontendGlyph
    rcall .Lmenu_ink
    mov r22,r12
    subi r22,-5
    mov r20,r17
    rcall .Lmenu_tile
    inc r12
    ldi r24,8
    cp r12,r24
    brlo .Lmenu_name_char
    inc r16
    cpi r16,2
    brlo .Lmenu_seat
#endif
.Lmenu_names_done:
    rjmp .Lmenu_done
.Lmenu_scores:
    menu_text .Ms_high,3,3
    ldi r20,4
    rcall .Lmenu_skill
    call JoustLocalScores_Workspace
    adiw r24,2
    movw r14,r24
    clr r12
    ldi r24,6
    mov r13,r24
.Lmenu_score_row:
    clr r16
    lds r24,joust_frontend_mode
    cpi r24,9
    brne 1f
    lds r24,ram+JO_PrevResetState
    cp r12,r24
    brne 1f
    ldi r16,1
    ldi r22,1
    mov r20,r13
    ldi r18,198
    rcall .Lmenu_tile
1:  mov r18,r12
    subi r18,-162
    tst r16
    breq 2f
    movw r30,r14
    ldd r18,Z+4
    subi r18,-160
2:  ldi r22,2
    mov r20,r13
    rcall .Lmenu_tile
    clr r17
.Lmenu_initial:
    movw r30,r14
    adiw r30,3
    tst r16
    breq 3f
    ldi r30,lo8(ram+JO_MenuJoyDebounceTimer)
    ldi r31,hi8(ram+JO_MenuJoyDebounceTimer)
3:  add r30,r17
    adc r31,r1
    ld r24,Z
    rcall .Lmenu_ink
    mov r22,r17
    subi r22,-5
    mov r20,r13
    rcall .Lmenu_tile
    inc r17
    cpi r17,3
    brlo .Lmenu_initial
    clr r17
.Lmenu_digit:
    mov r24,r17
    lsr r24
    movw r30,r14
    add r30,r24
    adc r31,r1
    ld r18,Z
    sbrs r17,0
    swap r18
    andi r18,15
    subi r18,-161
    mov r22,r17
    subi r22,-10
    mov r20,r13
    rcall .Lmenu_tile
    inc r17
    cpi r17,6
    brlo .Lmenu_digit
    ldi r18,161
    ldi r22,16
    mov r20,r13
    rcall .Lmenu_tile
    ldi r24,2
    add r13,r24
    ldi r24,6
    add r14,r24
    adc r15,r1
    inc r12
    ldi r24,5
    cp r12,r24
    brsh 4f
    rjmp .Lmenu_score_row
4:  lds r24,joust_frontend_mode
    cpi r24,9
    brne 5f
    lds r22,ram+JO_PrevSelectState
    subi r22,-5
    lds r20,ram+JO_PrevResetState
    lsl r20
    subi r20,-7
    ldi r18,209
    rcall .Lmenu_tile
    menu_text .Ms_letter,3,18
    menu_text .Ms_save,2,20
5:  call JoustLocalScores_Workspace
    movw r30,r24
    ld r24,Z
    tst r24
    brne 6f
    menu_text .Ms_sd,3,21
6:  rjmp .Lmenu_done
.Lmenu_connection:
    menu_text .Ms_net,6,8
#if WITH_UZENET
    call JoustNet_Phase
    mov r16,r24
    call JoustNet_Reason
    mov r17,r24
    /* Prefer live UM_STATUS_TEXT v2 unless syncing snapshot or firmware update error. */
    mov r24,r16
    subi r24,15
    cpi r24,3
    brlo .Lmenu_conn_fallback
    lds r25,joust_frontend_mode
    cpi r25,4
    brne 1f
    cpi r17,255
    breq .Lmenu_conn_fallback
1:  call JoustNet_StatusText
    mov r20,r24
    or r20,r25
    breq .Lmenu_conn_fallback
    movw r18,r24
    ldi r22,1
    ldi r20,12
    rcall .Lmenu_text_ram
    rjmp .Lmenu_cancel_check
.Lmenu_conn_fallback:
    mov r24,r17
#else
    clr r16
    clr r24
#endif
    lds r25,joust_frontend_mode
    cpi r25,4
    brne .Lmenu_status
    ldi r18,lo8(.Ms_error)
    ldi r19,hi8(.Ms_error)
    cpi r24,255
    brne 1f
    ldi r18,lo8(.Ms_update)
    ldi r19,hi8(.Ms_update)
    rjmp .Lmenu_message
1:  cpi r24,254
    brne 2f
    ldi r18,lo8(.Ms_timeout)
    ldi r19,hi8(.Ms_timeout)
    rjmp .Lmenu_message
2:  mov r25,r24
    swap r25
    andi r25,15
    cpi r25,3
    breq .Lmenu_desync
    cpi r24,38
    breq .Lmenu_desync
    cpi r24,39
    brne 3f
    ldi r18,lo8(.Ms_delay)
    ldi r19,hi8(.Ms_delay)
    rjmp .Lmenu_message
3:  cpi r24,42
    brne .Lmenu_message
    ldi r18,lo8(.Ms_sync_fail)
    ldi r19,hi8(.Ms_sync_fail)
    rjmp .Lmenu_message
.Lmenu_desync:
    ldi r18,lo8(.Ms_desync)
    ldi r19,hi8(.Ms_desync)
    rjmp .Lmenu_message
.Lmenu_status:
    mov r24,r16
    subi r24,15
    cpi r24,3
    brlo .Lmenu_sync
#if WITH_UZENET
    call JoustNet_Status
#else
    clr r24
#endif
    ldi r18,lo8(.Ms_connect)
    ldi r19,hi8(.Ms_connect)
    cpi r24,2
    brne 1f
    ldi r18,lo8(.Ms_join)
    ldi r19,hi8(.Ms_join)
1:  cpi r24,3
    brne 2f
    ldi r18,lo8(.Ms_player)
    ldi r19,hi8(.Ms_player)
2:  cpi r24,4
    brne 3f
    ldi r18,lo8(.Ms_ready)
    ldi r19,hi8(.Ms_ready)
3:  cpi r24,5
    breq .Lmenu_sync
    cpi r24,7
    brne 4f
    ldi r18,lo8(.Ms_input)
    ldi r19,hi8(.Ms_input)
4:  cpi r24,8
    brne .Lmenu_message
    ldi r18,lo8(.Ms_reconnect)
    ldi r19,hi8(.Ms_reconnect)
    rjmp .Lmenu_message
.Lmenu_sync:
    ldi r18,lo8(.Ms_sync)
    ldi r19,hi8(.Ms_sync)
.Lmenu_message:
    ldi r22,1
    ldi r20,12
    rcall .Lmenu_text
.Lmenu_cancel_check:
    mov r24,r16
    subi r24,15
    cpi r24,3
    brlo 1f
    menu_text .Ms_cancel,5,18
1:  rjmp .Lmenu_done
.size JoustFrontend_Draw,.-JoustFrontend_Draw

/* Local RAM text entry: callback in Y, RAM pointer r19:r18, x r22, y r20.
 * Newlines step y by 2 rows; lines clip to col 18 inside the 20-col screen. */
.Lmenu_text_ram:
    push r12
    push r13
    push r14
    push r15
    mov r12,r22
    mov r13,r20
    movw r14,r18
1:  movw r30,r14
    ld r24,Z+
    movw r14,r30
    tst r24
    breq 4f
    cpi r24,10
    brne 2f
    ldi r24,2
    add r13,r24
    ldi r24,1
    mov r12,r24
    rjmp 1b
2:  mov r25,r12
    cpi r25,19
    brsh 1b
    call JoustFrontendGlyph
    rcall .Lmenu_ink
    mov r22,r12
    mov r20,r13
    rcall .Lmenu_tile
    inc r12
    rjmp 1b
4:  pop r15
    pop r14
    pop r13
    pop r12
    ret

/* Local text entry: callback in Y, flash pointer r19:r18, x r22, y r20. */
.Lmenu_text:
    push r12
    push r13
    push r14
    push r15
    mov r12,r22
    mov r13,r20
    movw r14,r18
1:  movw r30,r14
    lpm r24,Z+
    movw r14,r30
    tst r24
    breq 2f
    call JoustFrontendGlyph
    rcall .Lmenu_ink
    mov r22,r12
    mov r20,r13
    rcall .Lmenu_tile
    inc r12
    rjmp 1b
2:  pop r15
    pop r14
    pop r13
    pop r12
    ret
.Lmenu_ink:
    clr r18
    tst r24
    breq 1f
    mov r18,r24
    subi r18,-160
1:  ret
.Lmenu_tile:
    clr r24
    clr r25
    movw r30,r28
    ijmp
.Lmenu_skill:
    lds r24,ram+JO_Difficulty
    andi r24,3
    ldi r22,4
    ldi r18,lo8(.Ms_beginner)
    ldi r19,hi8(.Ms_beginner)
    tst r24
    breq 1f
    ldi r18,lo8(.Ms_intermediate)
    ldi r19,hi8(.Ms_intermediate)
    ldi r22,2
    cpi r24,1
    breq 1f
    ldi r18,lo8(.Ms_advanced)
    ldi r19,hi8(.Ms_advanced)
    ldi r22,4
    cpi r24,2
    breq 1f
    ldi r18,lo8(.Ms_expert)
    ldi r19,hi8(.Ms_expert)
    ldi r22,5
1:  rjmp .Lmenu_text

.section .text.JoustFrontend_BootError,"ax",@progbits
.global JoustFrontend_BootError
.type JoustFrontend_BootError,@function
JoustFrontend_BootError:
    push r28
    push r29
    movw r28,r24
    menu_text .Ms_synth,4,9
    menu_text .Ms_no_audio,2,11
    pop r29
    pop r28
    ret
.size JoustFrontend_BootError,.-JoustFrontend_BootError

.section .progmem.joust_menu,"a",@progbits
.Ms_high: .asciz "HIGH SCORES"
.Ms_beginner: .asciz "< BEGINNER >"
.Ms_intermediate: .asciz "< INTERMEDIATE >"
.Ms_advanced: .asciz "< ADVANCED >"
.Ms_expert: .asciz "< EXPERT >"
.Ms_letter: .asciz "UP DOWN LETTER"
.Ms_save: .asciz "A NEXT START SAVE"
.Ms_sd: .asciz "SD UNAVAILABLE"
.Ms_synth: .asciz "SYNTH SOUND"
.Ms_no_audio: .asciz "NO SAMPLE AUDIO"
.Ms_demo: .asciz "DEMO"
.Ms_reconnect: .asciz "RECONNECTING"
.Ms_input: .asciz "WAITING INPUT"
.Ms_net: .asciz "UZENET"
.Ms_ready: .asciz "WAITING READY"
.Ms_player: .asciz "WAITING PLAYER"
.Ms_start: .asciz "START - OTHERS"
.Ms_late: .asciz "LATE JOIN"
.Ms_cancel: .asciz "B CANCEL"
.Ms_paused: .asciz "PAUSED"
.Ms_back: .asciz "BACK"
.Ms_quit: .asciz "QUIT"
.Ms_p1: .asciz "P1"
.Ms_p2: .asciz "P2"
.Ms_one: .asciz "1 PLAYER"
.Ms_two: .asciz "2 PLAYERS"
.Ms_update: .asciz "UPDATE ESP FIRMWARE"
.Ms_timeout: .asciz "CONNECTION TIMEOUT"
.Ms_desync: .asciz "GAME DESYNC"
.Ms_delay: .asciz "DELAY MISMATCH"
.Ms_sync_fail: .asciz "SYNC FAILED"
.Ms_error: .asciz "CONNECTION ERROR"
.Ms_sync: .asciz "SYNCING GAME"
.Ms_join: .asciz "JOINING ROOM"
.Ms_connect: .asciz "CONNECTING"
