#include <avr/io.h>
#include "frontend_data.h"
#include "link-config.h"
#ifndef GAUNTLET_TEST_PRESET
#define GAUNTLET_TEST_PRESET 1
#endif
#if !GAUNTLET_TAS_COMPAT && !GAUNTLET_C_REFERENCE && !GAUNTLET_PASSWORDS
.section .text.FrontendRun,"ax",@progbits
.global FrontendRun
.type FrontendRun,@function
/* r8:r9 pads, r10 shown, r11 selected, r12 confirmation countdown,
 * r13 next screen, r15:r14 previous pads, r17:r16 idle fields. */
FrontendRun:
    clr r26
    clr r27
    ldi r30,lo8(pm(.Lmenu_start))
    ldi r31,hi8(pm(.Lmenu_start))
    jmp __prologue_saves__+12
.Lmenu_start:
#if GAUNTLET_BL5
    sts save_pending,r1
#endif
    sts password_key,r1
    sts password_key+1,r1
    sts password_key+2,r1
    sts password_key+3,r1
    sts player_enabled,r1
    ldi r24,1
    sts gauntlet_frontend,r24
    sts player_count,r24
    sts player_mask,r24
    clr r16
1:  mov r24,r16
    ldi r22,3
    call PlayerSetClass
    inc r16
    cpi r16,4
    brlo 1b
#if GAUNTLET_UZENET
    sts gauntlet_online,r1
#endif
    ldi r24,255
    mov r10,r24
    clr r11
    clr r12
    clr r14
    clr r15
    clr r16
    clr r17
.Lmenu_preload:
    lds r24,gauntlet_frontend_skip
    tst r24
    brne .Lmenu_loop
    call FrontPreload
    sts s240_error,r24
    tst r24
    breq .Lmenu_loop
    call GameError
1:  lds r24,gauntlet_frontend_skip
    tst r24
    brne 2f
    clr r24
    call ReadJoypad
    sbrc r24,3
    rjmp 2f
    call WaitFrame
    rjmp 1b
2:  clr r24
    call ReadJoypad
    sbrs r24,3
    rjmp .Lmenu_preload
    call WaitFrame
    rjmp 2b
.Lmenu_loop:
    lds r24,gauntlet_frontend_skip
    tst r24
    breq 1f
    rjmp .Lmenu_exit
1:  lds r24,gauntlet_frontend
    cpi r24,3
    brsh .Lmenu_hero_screen
    dec r24
    rjmp .Lmenu_screen
.Lmenu_hero_screen:
    /* Reuse screens 2..21 in pairs: P0/P1 use (P0,P1), P2/P3 use (P2,P3). */
    subi r24,3
    mov r25,r24
    andi r25,2
    push r25
    mov r24,r25
    call GameBit
    and r24,r11
    pop r25
    breq .Lmenu_hero_blank
    push r25
    mov r24,r25
    inc r24
    call GameBit
    and r24,r11
    pop r25
    breq .Lmenu_hero_single
    push r25
    mov r24,r25
    inc r24
    call PlayerClass
    pop r25
    push r24
    mov r24,r25
    call PlayerClass
    lsl r24
    lsl r24
    pop r25
    add r24,r25
    subi r24,-6
    rjmp .Lmenu_screen
.Lmenu_hero_single:
    mov r24,r25
    call PlayerClass
    subi r24,-2
    rjmp .Lmenu_screen
.Lmenu_hero_blank:
    ldi r24,22
.Lmenu_screen:
    mov r13,r24
    cp r24,r10
    breq .Lmenu_ready
    clr r28
    cpi r24,2
    brlo .Lmenu_fade
    mov r24,r10
    cpi r24,255
    breq .Lmenu_fade
    cpi r24,2
    brsh .Lmenu_load
.Lmenu_fade:
    inc r28
    lds r24,s240_enabled
    tst r24
    breq .Lmenu_load
    clr r24
    call ScreenFade
.Lmenu_load:
    ldi r22,1
    eor r22,r28
    mov r24,r13
    call FrontLoad
    tst r28
    breq 1f
    ldi r24,1
    call ScreenFade
1:  mov r10,r13
    rcall .Lmenu_pads
    movw r14,r8
    lds r24,gauntlet_frontend
    cpi r24,2
    brne .Lmenu_ready
    clr r24
    call FrontCursor
.Lmenu_ready:
.global gauntlet_frontend_ready
gauntlet_frontend_ready:
    call WaitFrame
#if GAUNTLET_LINK_CABLE
    call LinkMenuTick
    tst r24
    breq 1f
    sts gauntlet_frontend,r1
    ldi r24,1
    rjmp .Lmenu_return
1:
#endif
    clr r24
    call GameAudioTick
    lds r24,gauntlet_frontend
    cpi r24,2
    brne 1f
    call FrontTalk
1:  lds r24,gauntlet_frontend
    cpi r24,1
    brne .Lmenu_input
    lds r22,game_music_frames
    mov r24,r22
    andi r24,3
    brne .Lmenu_input
    /* ((frame>>2)&31)*32 has no contribution from frame's high byte. */
    lsr r22
    lsr r22
    andi r22,31
    ldi r24,32
    mul r22,r24
    movw r22,r0
    clr r1
    clr r24
    clr r25
    subi r22,lo8(-FRONT_CYCLES)
    sbci r23,hi8(-FRONT_CYCLES)
    /* Complete the 24-bit subtract-negative addition in both builds.
     * ADC treated the low-word borrow as carry, selecting the wrong bank. */
    sbci r24,hh8(-FRONT_CYCLES)
    call FrontPalette
.Lmenu_input:
    rcall .Lmenu_pads
    movw r28,r14
    com r28
    com r29
    and r28,r8
    and r29,r9
    movw r14,r8
    lds r24,link_state
    cpi r24,2
    brne 1f
    rjmp .Lmenu_loop
1:  lds r24,gauntlet_frontend
    cpi r24,1
    brne .Lmenu_not_idle
    mov r24,r8
    or r24,r9
    brne .Lmenu_not_idle
    subi r16,lo8(-1)
    sbci r17,hi8(-1)
    cpi r16,lo8(2400)
    ldi r24,hi8(2400)
    cpc r17,r24
    brne .Lmenu_confirm
    ldi r24,1
    sts gauntlet_demo,r24
    ldi r24,100
    sts gauntlet_level,r24
    rjmp .Lmenu_exit
.Lmenu_not_idle:
    clr r16
    clr r17
.Lmenu_confirm:
    tst r12
    breq .Lmenu_actions
    rcall .Lmenu_held
    call FrontCursor
    ldi r24,1
    cp r24,r12
    brsh 1f
    dec r12
1:  cp r24,r12
    brne .Lmenu_loop_jump
    rcall .Lmenu_held
    tst r24
    brne .Lmenu_loop_jump
    clr r12
    clr r11
    rjmp .Lmenu_forward
.Lmenu_actions:
    sbrs r28,0
    rjmp .Lmenu_start_button
    lds r24,gauntlet_frontend
    cpi r24,2
    brlo .Lmenu_loop_jump
    dec r24
    sts gauntlet_frontend,r24
.Lmenu_loop_jump:
    rjmp .Lmenu_loop
.Lmenu_start_button:
    mov r24,r28
    andi r24,8
    sbrc r29,0
    ori r24,1
    tst r24
    breq .Lmenu_directions
    lds r24,gauntlet_frontend
    cpi r24,2
    brne .Lmenu_start_hero
    ldi r24,0x26
    call GameSound
    ldi r24,24
    mov r12,r24
    ldi r24,1
    call FrontCursor
    rjmp .Lmenu_loop
.Lmenu_start_hero:
    cpi r24,3
    brlo .Lmenu_forward
    subi r24,3
    call GameBit
    and r24,r11
    breq .Lmenu_loop_jump
    call GetVsyncCounter
    andi r24,31
    lds r30,gauntlet_frontend
    clr r31
    subi r30,lo8(-(password_key-3))
    sbci r31,hi8(-(password_key-3))
    st Z,r24
    lds r24,gauntlet_frontend
    subi r24,2
    lds r25,player_count
    cp r24,r25
    brlo .Lmenu_forward
.Lmenu_release:
    /* All active pads must release confirmation before entering the game. */
    call ReadPlayerPads
    ldi r30,lo8(player_buttons)
    ldi r31,hi8(player_buttons)
    clr r8
    clr r9
    ldi r18,4
2:  ld r24,Z+
    ld r25,Z+
    or r8,r24
    or r9,r25
    dec r18
    brne 2b
    rcall .Lmenu_held
    tst r24
    brne 1f
    rjmp .Lmenu_exit
1:
    call WaitFrame
    clr r24
    call GameAudioTick
    rjmp .Lmenu_release
.Lmenu_forward:
    lds r24,gauntlet_frontend
    inc r24
    sts gauntlet_frontend,r24
    rjmp .Lmenu_loop
.Lmenu_directions:
    lds r24,gauntlet_frontend
    cpi r24,2
    brne .Lmenu_hero_direction
    mov r24,r28
    andi r24,244
    brne 1f
    rjmp .Lmenu_loop
1:
    lds r24,player_count
#if GAUNTLET_UZENET
    lds r25,gauntlet_online
    tst r25
    breq 1f
    ldi r24,5
1:  mov r25,r28
    andi r25,80
    breq 2f
    dec r24
    brne 3f
    ldi r24,5
    rjmp 3f
2:  inc r24
    cpi r24,6
    brlo 3f
    ldi r24,1
3:  clr r25
    cpi r24,5
    brne 4f
    inc r25
    ldi r24,1
4:  sts gauntlet_online,r25
#else
    mov r25,r28
    andi r25,80
    breq 2f
    dec r24
    brne 3f
    ldi r24,4
    rjmp 3f
2:  inc r24
    cpi r24,5
    brlo 3f
    ldi r24,1
3:
#endif
    sts player_count,r24
    call GameBit
    dec r24
    sts player_mask,r24
    clr r24
    call FrontCursor
    ldi r24,0x1a
    call GameSound
    rjmp .Lmenu_loop
.Lmenu_hero_direction:
    cpi r24,3
    brlo .Lmenu_exit_direction
    mov r24,r28
    andi r24,240
    breq .Lmenu_exit_direction
    clr r22
    sbrc r28,4
    rjmp 1f
    inc r22
    sbrc r28,6
    rjmp 1f
    inc r22
    sbrs r28,5
    inc r22
1:  lds r24,gauntlet_frontend
    subi r24,3
    push r24
    call PlayerSetClass
    pop r24
    call GameBit
    or r11,r24
.Lmenu_exit_direction:
    rjmp .Lmenu_loop
.Lmenu_exit:
    lds r24,s240_enabled
    tst r24
    breq 1f
    clr r24
    call ScreenFade
1:
#if GAUNTLET_BL5
    lds r24,gauntlet_frontend_skip
    lds r25,gauntlet_demo
    or r24,r25
    brne 3f
    clr r24
    call SaveMenu
#if GAUNTLET_TEST_PRESET
    tst r24
    brne 2f
#endif
3:
#endif
#if GAUNTLET_TEST_PRESET
    lds r24,gauntlet_frontend_skip
    lds r25,gauntlet_demo
    or r24,r25
    brne 2f
    call FrontLevel
#endif
2:
    sts gauntlet_frontend,r1
    ldi r24,1
    sts player_enabled,r24
    sts s240_enabled,r1
    call ApuSilence
    clr r24
.Lmenu_return:
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    ldi r30,12
    jmp __epilogue_restores__+12
.Lmenu_pads:
    call ReadPlayerPads
    lds r8,player_buttons
    lds r9,player_buttons+1
    lds r24,gauntlet_frontend
    subi r24,3
    cpi r24,4
    brsh 1f
    tst r24
    breq 1f
    lsl r24
    ldi r30,lo8(player_buttons)
    ldi r31,hi8(player_buttons)
    add r30,r24
    adc r31,r1
    ld r24,Z+
    ld r25,Z
    or r8,r24
    or r9,r25
1:  ret
.Lmenu_held:
    clr r24
    sbrc r8,3
    inc r24
    sbrc r9,0
    ldi r24,1
    ret
.size FrontendRun,.-FrontendRun
#endif
