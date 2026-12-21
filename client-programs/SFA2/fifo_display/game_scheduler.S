/* GPL-3.0-or-later. Foreground battle dispatch, menus and CPU scheduling.
 * Inputs retain original SNES bit positions; no pulse waits or IRQ masks. */
#include <avr/io.h>
#include "loader_runtime.inc"
#include "voice_event_ids.h"
.macro FUNC name
.section .text.\name,"ax",@progbits
.global \name
.type \name,@function
\name:
.endm
FUNC TimeDecision
    push r16
    push r28
    push r29
    ldi r18,1
    sts round_timeout,r18
    ldi r18,180
    sts game+26,r18
    sts game+51,r1
    ldi r18,2
    sts presentation_mode,r18
    sts presentation_mask,r1
    clr r16
.Ldecision_loop:
    ldi r28,lo8(game)
    ldi r29,hi8(game)
    sbrc r16,0
    adiw r28,10
    movw r24,r28
    clr r22
    call State
    std Y+6,r1
    ldi r30,lo8(game+29)
    ldi r31,hi8(game+29)
    tst r16
    breq 1f
    adiw r30,5
1:  std Z+2,r1
    ldi r30,lo8(game+5)
    ldi r31,hi8(game+5)
    sbrs r16,0
    adiw r30,10
    ld r18,Z
    ldd r19,Y+5
    cp r18,r19
    brsh .Ldecision_next
    ldd r18,Y+9
    inc r18
    std Y+9,r18
    cpi r18,2
    brne 1f
    mov r18,r16
    inc r18
    sts game+27,r18
1:  mov r24,r16
    ldi r22,1
    call PresentationBegin
.Ldecision_next:
    inc r16
    cpi r16,2
    brlo .Ldecision_loop
    jmp CombatRestore4
FUNC StepFighters
    push r14
    push r15
    push r16
    mov r15,r24
    clr r14
    lds r18,game+2
    cpi r18,21
    brne 1f
    inc r14
1:  lds r18,game+12
    cpi r18,21
    brne 1f
    ldi r18,2
    or r14,r18
1:  clr r16
.Lfighters_loop:
    mov r24,r16
    call CustomPaused
    brne .Lfighters_next
    mov r18,r14
    tst r16
    breq 1f
    lsr r18
1:  sbrc r18,0
    rjmp .Lfighters_next
    ldi r30,lo8(game)
    ldi r31,hi8(game)
    sbrc r16,0
    adiw r30,10
    ldd r18,Z+2
    cpi r18,20
    brne 1f
    mov r24,r16
    call ThrowAdvance
    rjmp .Lfighters_next
1:  cpi r18,21
    breq .Lfighters_next
    cpi r18,22
    breq .Lfighters_next
    mov r24,r16
    mov r22,r15
    call StepFighter
.Lfighters_next:
    inc r16
    cpi r16,2
    brlo .Lfighters_loop
    jmp CombatRestore5
FUNC GameStep
    push r16
    call StepPrepare
    sbrc r24,7
    rjmp .Lstep_exit
    mov r16,r24
    andi r24,4
    call StepFighters
    mov r24,r16
    andi r24,3
    mov r22,r16
    andi r22,4
    pop r16
    jmp StepFinish
.Lstep_exit:
    pop r16
    ret
FUNC GameTick
    clr r22
    clr r23
    jmp GameTickPair
FUNC GameTickPair
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    andi r25,127
    andi r23,127
    movw r8,r24
    movw r10,r22
    sts game_gui_sound,r1
    lds r18,game+22
    lds r19,game+23
    com r18
    com r19
    movw r12,r8
    and r12,r18
    and r13,r19
    lds r18,game+24
    lds r19,game+25
    com r18
    com r19
    movw r14,r10
    and r14,r18
    and r15,r19
    lds r18,game_campaign
    tst r18
    brne .Lscheduler_far_173
    jmp .Ltick_menu
.Lscheduler_far_173:
    lds r18,game_menu
    tst r18
    breq .Lscheduler_far_176
    jmp .Ltick_menu
.Lscheduler_far_176:
    lds r18,game_pause
    tst r18
    breq .Ltick_pause_begin
    movw r16,r12
    lds r18,pause_owner
    tst r18
    breq 1f
    movw r16,r14
1:  call TickPrevious
    call TickMute
    mov r18,r16
    andi r18,48
    breq .Ltick_pause_confirm
    lds r18,game_pause
    ldi r19,3
    sub r19,r18
    sts game_pause,r19
    ldi r18,1
    sts game_gui_sound,r18
.Ltick_pause_confirm:
    mov r18,r16
    andi r18,9
    sbrc r17,0
    ori r18,1
    tst r18
    brne .Lscheduler_far_202
    jmp .Ltick_return
.Lscheduler_far_202:
    lds r18,game_pause
    cpi r18,2
    brne .Ltick_unpause
    call GameOpenTitle
    sts game+22,r8
    sts game+23,r9
    rjmp .Ltick_confirm_return
.Ltick_unpause:
    sts game_pause,r1
.Ltick_confirm_return:
    ldi r18,2
    sts game_gui_sound,r18
    jmp .Ltick_return
.Ltick_pause_begin:
    mov r18,r12
    lds r19,game_mode
    cpi r19,1
    brne 1f
    or r18,r14
1:  sbrs r18,3
    rjmp .Ltick_menu
    clr r18
    sbrs r12,3
    inc r18
    sts pause_owner,r18
    ldi r18,1
    sts game_pause,r18
    ldi r18,2
    sts game_gui_sound,r18
    call TickPrevious
    call TickMute
    jmp .Ltick_return
.Ltick_menu:
    lds r18,game_menu
    cpi r18,3
    brne .Ltick_title
    lds r24,game+20
    lds r25,game+21
    cpi r24,48
    cpc r25,r1
    brsh .Ltick_versus_ready
    adiw r24,1
    sts game+20,r24
    sts game+21,r25
    jmp .Ltick_return
.Ltick_versus_ready:
    call TickPrevious
    lds r24,game_prefight
    lds r25,game_prefight+1
    mov r18,r24
    or r18,r25
    brne .Lscheduler_far_254
    jmp .Ltick_return
.Lscheduler_far_254:
    sbiw r24,1
    sts game_prefight,r24
    sts game_prefight+1,r25
    breq .Lscheduler_far_258
    jmp .Ltick_return
.Lscheduler_far_258:
    lds r18,game+27
    tst r18
    breq .Ltick_versus_start
    call GameOpenSelect
    rjmp .Ltick_versus_restore
.Ltick_versus_start:
    sts game_menu,r1
    call GameStartFight
.Ltick_versus_restore:
    call TickPrevious
    jmp .Ltick_return
.Ltick_title:
    cpi r18,2
    breq .Lscheduler_far_272
    jmp .Ltick_select
.Lscheduler_far_272:
    sts game+22,r8
    sts game+23,r9
    lds r24,game_title_choice
    sbrc r12,5
    rjmp .Ltick_title_down
    sbrs r12,4
    rjmp .Ltick_title_level
    ldi r22,2
    rjmp .Ltick_title_change
.Ltick_title_down:
    ldi r22,1
.Ltick_title_change:
    call TickModuloThree
    sts game_title_choice,r24
.Ltick_title_level:
    lds r18,game_title_choice
    tst r18
    brne .Ltick_title_sound
    lds r24,game_difficulty
    sbrc r12,7
    rjmp .Ltick_title_right
    sbrs r12,6
    rjmp .Ltick_title_sound
    ldi r22,2
    rjmp .Ltick_level_change
.Ltick_title_right:
    ldi r22,1
.Ltick_level_change:
    call TickModuloThree
    sts game_difficulty,r24
.Ltick_title_sound:
    mov r18,r12
    andi r18,48
    lds r19,game_title_choice
    tst r19
    brne 1f
    mov r19,r12
    andi r19,192
    or r18,r19
1:  tst r18
    breq .Ltick_title_confirm
    ldi r18,1
    sts game_gui_sound,r18
.Ltick_title_confirm:
    mov r18,r12
    andi r18,9
    sbrc r13,0
    ori r18,1
    tst r18
    brne .Lscheduler_far_322
    jmp .Ltick_return
.Lscheduler_far_322:
    lds r18,game_title_choice
    cpi r18,2
    brlo .Lscheduler_far_325
    jmp .Ltick_return
.Lscheduler_far_325:
    sts game_mode,r18
    call GameOpenSelect
    call TickPrevious
    jmp .Ltick_confirm_return
.Ltick_select:
    tst r18
    brne .Lscheduler_far_332
    jmp .Ltick_battle
.Lscheduler_far_332:
    lds r18,game_select_slot
    tst r18
    breq 1f
    movw r12,r14
1:  call TickPrevious
    lds r16,game_player
    mov r18,r12
    andi r18,240
    breq .Ltick_select_moved
    ldi r17,1
    mov r18,r12
    andi r18,48
    breq 1f
    ldi r17,7
1:  mov r24,r16
    mov r22,r12
    andi r22,80
    call TickFighterNext
    mov r16,r24
    dec r17
    brne 1b
.Ltick_select_moved:
    lds r18,game_player
    cp r16,r18
    breq 1f
    sts game_player,r16
    sts game+20,r1
    sts game+21,r1
    ldi r18,1
    sts game_gui_sound,r18
1:  lds r24,game+20
    lds r25,game+21
    adiw r24,1
    sts game+20,r24
    sts game+21,r25
    mov r18,r12
    andi r18,11
    mov r19,r13
    andi r19,15
    or r18,r19
    brne .Lscheduler_far_373
    jmp .Ltick_return
.Lscheduler_far_373:
    lds r18,game_mode
    cpi r18,1
    brne .Ltick_select_begin
    lds r18,game_select_slot
    tst r18
    brne .Ltick_select_begin
    lds r18,game_player
    sts select_first,r18
    ldi r18,1
    sts game_select_slot,r18
    rjmp .Ltick_select_restore
.Ltick_select_begin:
    clr r24
    lds r18,game_mode
    cpi r18,1
    brne 1f
    lds r24,game_player
    cpi r24,3
    brsh 1f
    ldi r22,2
    call TickModuloThree
1:  sts game_opponent,r24
    lds r18,game_mode
    cpi r18,1
    brne 1f
    lds r18,select_first
    sts game_player,r18
1:  call GameBeginMatch
.Ltick_select_restore:
    call TickPrevious
    jmp .Ltick_confirm_return
.Ltick_battle:
    lds r18,game_campaign
    tst r18
    breq .Ltick_battle_inputs
    lds r18,game+27
    tst r18
    breq .Ltick_battle_inputs
    lds r18,game+26
    tst r18
    brne .Ltick_battle_inputs
    lds r18,presentation_mode
    cpi r18,2
    brne .Ltick_battle_inputs
    lds r16,game_opponent
    inc r16
.Ltick_next_rival:
    cpi r16,L_FIGHTER_COUNT
    brsh .Ltick_campaign_result
    mov r24,r16
    call FighterOpponent
    call TickFighterEnabled
    tst r24
    brne .Ltick_campaign_result
    inc r16
    rjmp .Ltick_next_rival
.Ltick_campaign_result:
    lds r18,game_mode
    tst r18
    brne .Ltick_campaign_select
    lds r18,game+27
    cpi r18,1
    brne .Ltick_campaign_select
    cpi r16,L_FIGHTER_COUNT
    brsh .Ltick_campaign_end
    sts game_opponent,r16
    call GameBeginMatch
    jmp .Ltick_return
.Ltick_campaign_end:
    ldi r18,3
    sts game_menu,r18
    sts game_prefight,r1
    sts game_prefight+1,r1
    jmp .Ltick_return
.Ltick_campaign_select:
    call GameOpenSelect
    jmp .Ltick_return
.Ltick_battle_inputs:
    lds r18,game_mode
    cpi r18,1
    brne 1f
    movw r22,r10
    jmp .Ltick_step
1:  lds r18,presentation_mode
    lds r19,game_prefight
    or r18,r19
    lds r19,game_prefight+1
    or r18,r19
    breq .Ltick_cpu_hold
    clr r22
    clr r23
    jmp .Ltick_step
.Ltick_cpu_hold:
    lds r18,game+51
    tst r18
    brne .Ltick_previous_step
    call GameSuperPause
    tst r24
    brne .Ltick_previous_step
    lds r18,game_difficulty
    ldi r19,7
    cpi r18,0
    brne 1f
    ldi r19,31
    rjmp 2f
1:  cpi r18,1
    brne 2f
    ldi r19,15
2:  lds r20,game+20
    and r19,r20
    brne 1f
    lds r19,cpu_due
    ori r19,1
    sts cpu_due,r19
1:  ldi r19,3
    tst r18
    brne 2f
    ldi r19,7
2:  and r19,r20
    brne 1f
    lds r19,cpu_due
    ori r19,2
    sts cpu_due,r19
1:  lds r18,game_cpu_defer
    tst r18
    breq .Ltick_cpu
.Ltick_previous_step:
    lds r22,game+24
    lds r23,game+25
    jmp .Ltick_step
.Ltick_cpu:
    lds r16,game+10
    lds r17,game+11
    lds r18,game
    lds r19,game+1
    sub r16,r18
    sbc r17,r19
    ldi r18,128
    mov r12,r18
    ldi r18,64
    mov r13,r18
    cp r1,r16
    cpc r1,r17
    brge 1f
    mov r18,r12
    mov r12,r13
    mov r13,r18
1:  clr r14
    clr r15
    sbrs r17,7
    rjmp 1f
    neg r17
    neg r16
    sbci r17,0
1:  ldi r18,36
    cp r18,r16
    cpc r1,r17
    brge .Ltick_cpu_guard
    mov r14,r12
    rjmp .Ltick_cpu_due
.Ltick_cpu_guard:
    lds r18,game+2
    cpi r18,2
    breq .Ltick_cpu_guard_tick
    cpi r18,3
    breq .Ltick_cpu_guard_tick
    cpi r18,11
    breq .Ltick_cpu_guard_tick
    cpi r18,12
    breq .Ltick_cpu_guard_tick
    cpi r18,4
    brne .Ltick_cpu_due
.Ltick_cpu_guard_tick:
    lds r19,game+20
    andi r19,48
    breq .Ltick_cpu_due
    mov r14,r13
    cpi r18,12
    brne .Ltick_cpu_due
    ldi r18,32
    or r14,r18
.Ltick_cpu_due:
    lds r18,cpu_due
    sbrs r18,0
    jmp .Ltick_cpu_cancel
    lds r18,game+28
    ldi r19,17
    mul r18,r19
    mov r18,r0
    clr r1
    subi r18,-43
    sts game+28,r18
    lds r18,game+136
    cpi r18,48
    brlo .Ltick_cpu_near
    ldi r24,lo8(game+10)
    ldi r25,hi8(game+10)
    call Ready
    tst r24
    breq .Ltick_cpu_near
    cpi r16,80
    cpc r17,r1
    brge .Ltick_cpu_near
    ldi r18,4
    mov r15,r18
    lds r18,game+28
    sbrs r18,5
    lsl r15
    ldi r18,128
    or r15,r18
    clr r14
    jmp .Ltick_cpu_cancel
.Ltick_cpu_near:
    cpi r16,25
    cpc r17,r1
    brge .Ltick_cpu_projectile
    lds r18,game+28
    sbrs r18,5
    rjmp .Ltick_cpu_projectile
    mov r14,r12
    ldi r18,2
    or r14,r18
    clr r15
    rjmp .Ltick_cpu_cancel
.Ltick_cpu_projectile:
    ldi r18,48
    cp r18,r16
    cpc r1,r17
    brge .Ltick_cpu_attack
    lds r18,game+36
    tst r18
    brne .Ltick_cpu_attack
    ldi r18,2
    or r14,r18
    ldi r18,128
    or r15,r18
    rjmp .Ltick_cpu_cancel
.Ltick_cpu_attack:
    cpi r16,48
    cpc r17,r1
    brge .Ltick_cpu_jump
    lds r24,game+28
    ldi r22,6
    call __udivmodqi4
    mov r30,r25
    clr r31
    lsl r30
    rol r31
    subi r30,lo8(-(buttons))
    sbci r31,hi8(-(buttons))
    lpm r18,Z+
    lpm r19,Z
    or r14,r18
    or r15,r19
    lds r18,game+28
    sbrs r18,3
    rjmp .Ltick_cpu_cancel
    ldi r18,32
    or r14,r18
    rjmp .Ltick_cpu_cancel
.Ltick_cpu_jump:
    lds r18,game+28
    andi r18,7
    brne .Ltick_cpu_cancel
    ldi r18,16
    or r14,r18
.Ltick_cpu_cancel:
    lds r18,cpu_due
    sbrs r18,1
    rjmp .Ltick_cpu_variants
    lds r18,game+18
    tst r18
    breq .Ltick_cpu_variants
    ldi r24,1
    call Cancelable
    tst r24
    breq .Ltick_cpu_variants
    clr r14
    ldi r18,132
    mov r15,r18
    lds r18,game+136
    cpi r18,48
    brsh .Ltick_cpu_variants
    ldi r18,2
    mov r14,r18
    ldi r18,128
    mov r15,r18
    cpi r16,32
    cpc r17,r1
    brge .Ltick_cpu_variants
    clr r14
    ldi r18,130
    mov r15,r18
.Ltick_cpu_variants:
    sts cpu_due,r1
    sbrs r15,7
    rjmp .Ltick_cpu_defense
    ldi r24,1
    call FighterIdentity
    cpi r24,2
    brlo .Ltick_cpu_defense
    sbrs r14,1
    rjmp .Ltick_cpu_variant_kick
    lds r18,game+28
    sbrs r18,3
    rjmp .Ltick_cpu_variant_kick
    clr r14
    ldi r18,129
    mov r15,r18
.Ltick_cpu_variant_kick:
    sbrs r15,1
    rjmp .Ltick_cpu_defense
    lds r18,game+28
    sbrs r18,4
    rjmp .Ltick_cpu_defense
    ldi r18,1
    mov r14,r18
    ldi r18,128
    mov r15,r18
.Ltick_cpu_defense:
    lds r18,game+12
    cpi r18,21
    brne .Ltick_cpu_dizzy
    lds r18,game+20
    sbrc r18,0
    rjmp .Ltick_cpu_dizzy
    mov r14,r12
    ldi r18,2
    or r14,r18
    clr r15
.Ltick_cpu_dizzy:
    lds r18,game+12
    cpi r18,22
    brne .Ltick_cpu_step
    ldi r18,128
    mov r14,r18
    ldi r18,1
    mov r15,r18
    lds r18,game+20
    sbrs r18,0
    rjmp .Ltick_cpu_step
    ldi r18,65
    mov r14,r18
    clr r15
.Ltick_cpu_step:
    movw r22,r14
.Ltick_step:
    movw r24,r8
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    jmp GameStep
.Ltick_return:
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    ret
.type TickPrevious,@function
TickPrevious:
    sts game+22,r8
    sts game+23,r9
    sts game+24,r10
    sts game+25,r11
    ret
.type TickMute,@function
TickMute:
    ldi r18,VOICE_NONE
    sts game_voice,r18
    sts game_voice+1,r18
    sts game_meter_event,r1
    ret
.type TickModuloThree,@function
TickModuloThree:
    /* Exact (uint8 value +1/+2)%3, including the256/257 sums.
     * floor(byte*171/512) gives byte/3;256 contributes one. */
    clr r25
    add r24,r22
    adc r25,r1
    ldi r18,171
    mul r24,r18
    mov r18,r1
    lsr r18
    clr r1
    mov r19,r18
    lsl r18
    add r18,r19
    sub r24,r18
    add r24,r25
    cpi r24,3
    brlo 1f
    subi r24,3
1:  ret
.type TickFighterEnabled,@function
TickFighterEnabled:
    cpi r24,5
    breq 1f
    cpi r24,14
    breq 1f
    cpi r24,16
    breq 1f
    cpi r24,17
    breq 1f
    ldi r24,1
    ret
1:  clr r24
    ret
.type TickFighterNext,@function
TickFighterNext:
    mov r20,r24
1:  tst r22
    breq 2f
    tst r20
    brne 3f
    ldi r20,L_FIGHTER_COUNT
3:  dec r20
    rjmp 4f
2:  inc r20
    cpi r20,L_FIGHTER_COUNT
    brne 4f
    clr r20
4:  mov r24,r20
    call TickFighterEnabled
    tst r24
    breq 1b
    mov r24,r20
    ret
