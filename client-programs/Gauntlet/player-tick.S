#include <avr/io.h>
#include "nes-cache.h"
#if !GAUNTLET_TAS_COMPAT && !GAUNTLET_DIAGNOSTICS && !GAUNTLET_C_REFERENCE
/* Exact PlayerTick orchestration. Retained C is the component reference.
 * r5 player, r6/r7 pickup center, r8 prior work, r9 pickup work,
 * r10 held potion, r11 potion edge, r12:r13 buttons, r16/r17 direction.
 * r2-r4 are unused; shared save/restore starts at r5 (15 saved registers).
 * No local frame or changes to gameplay limits/order. */
.section .text.PlayerTick,"ax",@progbits
.global PlayerTick
.type PlayerTick,@function
PlayerTick:
    clr r26
    clr r27
    ldi r30,lo8(pm(.Lpt_start))
    ldi r31,hi8(pm(.Lpt_start))
    jmp __prologue_saves__+6
.Lpt_start:
    mov r5,r22
    movw r12,r24
    lds r24,player_px
    lds r25,player_px+1
    mov r18,r24
    andi r18,1
    lsr r25
    ror r24
    subi r24,-4
    mov r6,r24
    lds r24,player_py
    lds r25,player_py+1
    mov r19,r24
    andi r19,1
    lsl r19
    or r18,r19
    sts collect_fraction,r18
    lsr r25
    ror r24
    subi r24,-4
    mov r7,r24
    lds r8,interaction_work
    clr r9
    clr r10
    sbrc r12,0
    inc r10
    sbrc r13,1
    inc r10
    breq 1f
    ldi r24,1
    mov r10,r24
1:  clr r11
    lds r24,bomb_held
    tst r24
    brne 1f
    mov r11,r10
1:  sts bomb_held,r10
    mov r24,r13
    andi r24,1
    sts player_firing,r24
    lds r24,player_notice
    tst r24
    breq 1f
    dec r24
    sts player_notice,r24
1:  lds r24,player_invulnerable
    tst r24
    breq 1f
    dec r24
    sts player_invulnerable,r24
1:  lds r24,player_teleport
    tst r24
    brne .Lpt_death
    lds r24,player_attack
    tst r24
    breq .Lpt_death
    dec r24
    cpi r24,128
    brne 1f
    clr r24
1:  sts player_attack,r24
    tst r24
    breq .Lpt_death
    sbrc r24,7
    rjmp .Lpt_death
    lds r25,player_upgrades
    sbrs r25,2
    rjmp .Lpt_death
    dec r24
    sts player_attack,r24
.Lpt_death:
    rcall .Lpt_health
    brne .Lpt_revive
    mov r24,r5
    call GameBit
    lds r25,dead_players
    and r24,r25
    brne .Lpt_revive
    lds r24,interaction_work
    tst r24
    brne 1f
    mov r24,r5
    call PlayerDeath
1:  rjmp .Lpt_done
.Lpt_revive:
    sbrs r12,3
    rjmp .Lpt_teleport
    rcall .Lpt_health
    brne .Lpt_teleport
    mov r24,r5
    call GameBit
    com r24
    lds r25,dead_players
    and r24,r25
    sts dead_players,r24
    call HealthLimit
    sts player_health,r24
    sts player_health+1,r25
    ldi r24,60
    sts player_invulnerable,r24
.Lpt_teleport:
    rcall .Lpt_health
    breq .Lpt_contact
    movw r24,r12
    mov r22,r5
    call TeleportTick
    tst r24
    breq .Lpt_contact
    rjmp .Lpt_view
.Lpt_contact:
    rcall .Lpt_health
    breq .Lpt_potion
    lds r24,interaction_work
    tst r24
    brne .Lpt_potion
    mov r24,r6
    mov r22,r7
    clr r20
    call ContactAt
    mov r14,r24
    clr r15
    tst r24
    breq .Lpt_potion
    ldi r25,4
    sbiw r24,1
    call NesReadSlow
    mov r15,r24
    cpi r24,0x2e
    brlo 1f
    rcall .Lpt_touch
    lds r9,interaction_work
    sts interaction_work,r1
1:  mov r24,r15
    cpi r24,1
    brne 1f
    rcall .Lpt_touch
    rjmp .Lpt_view
1:  andi r24,254
    cpi r24,16
    brne .Lpt_potion
    rcall .Lpt_touch
    lds r24,player_exit
    tst r24
    breq .Lpt_potion
    rjmp .Lpt_view
.Lpt_potion:
    rcall .Lpt_health
    brne 1f
    rjmp .Lpt_collect
1:  tst r11
    breq .Lpt_direction
    lds r24,player_bombs
    tst r24
    breq .Lpt_direction
    lds r25,bomb_cursor
    cpi r25,128
    brne .Lpt_direction
    dec r24
    sts player_bombs,r24
    sts bomb_cursor,r1
    lds r24,player_upgrades
    andi r24,8
    mov r22,r24
    lsr r24
    lds r25,player_class
    or r24,r25
    sts bomb_class,r24
    or r22,r25
    ori r22,64
    sts s240_cache+NES_CACHE_ZERO+4,r22
    sts s240_cache+NES_CACHE_ZERO+46,r1
    ldi r24,0x15
    call GameSound
.Lpt_direction:
    clr r16
    sbrc r12,7
    inc r16
    sbrc r12,6
    dec r16
    clr r17
    sbrc r12,5
    inc r17
    sbrc r12,4
    dec r17
    mov r24,r16
    or r24,r17
    breq .Lpt_move
    lds r24,player_effects
    sbrs r24,6
    rjmp .Lpt_move
    lds r24,game_frame
    andi r24,24
    brne .Lpt_move
    rcall .Lpt_facing
    lds r25,game_frame
    swap r25
    lsr r25
    eor r24,r25
    andi r24,7
    ldi r30,lo8(dx)
    ldi r31,hi8(dx)
    add r30,r24
    adc r31,r1
    lpm r16,Z
    ldi r30,lo8(dy)
    ldi r31,hi8(dy)
    add r30,r24
    adc r31,r1
    lpm r17,Z
.Lpt_move:
    mov r24,r16
    or r24,r17
    breq .Lpt_shot
    tst r10
    brne .Lpt_shot
    lds r24,player_attack
    sbrc r24,7
    rjmp .Lpt_shot
    lds r24,player_firing
    tst r24
    brne .Lpt_shot
    mov r24,r16
    mov r22,r17
    mov r20,r5
    mov r18,r8
    call PlayerMotion
    mov r16,r24
    mov r17,r25
.Lpt_shot:
    tst r10
    breq 1f
    rjmp .Lpt_collect
1:
    lds r24,player_transition
    lds r25,interaction_work
    or r24,r25
    breq 1f
    rjmp .Lpt_collect
1:
    sbrs r13,0
    rjmp .Lpt_collect
    lds r24,player_attack
    sbrc r24,7
    rjmp .Lpt_collect
    ldi r24,6
    mul r5,r24
    ldi r28,lo8(shots)
    ldi r29,hi8(shots)
    add r28,r0
    adc r29,r1
    clr r1
    ldd r24,Y+5
    tst r24
    brne .Lpt_collect
    sts player_attack,r1
    lds r24,player_effects+3
    tst r24
    breq 1f
    dec r24
    sts player_effects+3,r24
    rjmp 2f
1:  lds r24,player_effects
    andi r24,239
    sts player_effects,r24
2:  mov r24,r16
    or r24,r17
    breq 1f
    rcall .Lpt_facing
    sts player_direction,r24
1:  mov r24,r5
    subi r24,-0x1d
    clr r22
    call LobWrite
    lds r24,player_px
    lds r25,player_px+1
    adiw r24,6
    st Y,r24
    std Y+1,r25
    lds r24,player_py
    lds r25,player_py+1
    adiw r24,6
    std Y+2,r24
    std Y+3,r25
    lds r24,player_direction
    std Y+4,r24
    ldi r24,64
    std Y+5,r24
    ldi r24,0x18
    call GameSound
.Lpt_collect:
    rcall .Lpt_health
    breq .Lpt_view
    lds r24,interaction_work
    or r24,r9
    brne .Lpt_view
    mov r24,r6
    mov r22,r7
    call CollectAt
.Lpt_view:
    lds r24,interaction_work
    or r24,r9
    sts interaction_work,r24
    lds r25,player_teleport
    ldi r24,255
    tst r25
    brne .Lpt_pose
    lds r25,player_exit
    ldi r24,14
    tst r25
    brne .Lpt_pose
    lds r25,player_attack
    ldi r24,16
    cpi r25,7
    brlo 1f
    cpi r25,128
    brlo 2f
1:  lds r24,player_moves
    andi r24,8
2:  lds r25,player_direction
    add r24,r25
.Lpt_pose:
    sts player_pose,r24
    lds r24,player_effects
    sbrs r24,0
    rjmp 1f
    lds r24,game_frame
    sbrc r24,0
    rjmp 1f
    ldi r24,255
    sts player_pose,r24
1:  lds r24,view_player
    cp r5,r24
    brne .Lpt_done
    ldi r24,1
    call CameraUpdate
.Lpt_done:
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    ldi r30,15
    jmp __epilogue_restores__+6
.Lpt_touch:
    mov r24,r14
    jmp Touch
.Lpt_facing:
    mov r24,r16
    mov r22,r17
    jmp Facing
.Lpt_health:
    lds r24,player_health
    lds r25,player_health+1
    or r24,r25
    ret
.size PlayerTick,.-PlayerTick
#endif
