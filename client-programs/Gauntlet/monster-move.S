#include "nes-cache.h"
#if !GAUNTLET_TAS_COMPAT && !GAUNTLET_C_REFERENCE && !GAUNTLET_STRESS_TEST
.section .text.Move,"ax",@progbits
.global Move
.type Move,@function
/* Slot r24, Monster* r23:r22. Keep kind in r15, slot r16, direction r17
 * and record in Y. Special actor dispatch needs no register-save frame. */
Move:
    movw r30,r22
    ldd r18,Z+2
    cpi r18,27
    brne 1f
    jmp Dragon
1:  cpi r18,25
    brne 2f
    jmp Slime
2:  cpi r18,26
    brne 3f
    jmp Teleporter
3:  push r15
    push r16
    push r17
    push r28
    push r29
    mov r15,r18
    mov r16,r24
    movw r28,r22
    cpi r18,3
    brne .Lmove_enemy
    ldd r17,Y+4
    andi r17,7
    ldi r24,8
    std Y+4,r24
    ldi r24,255
    rjmp .Lmove_due_block
.Lmove_enemy:
    cpi r18,24
    breq .Lmove_due_death
    cpi r18,21
    breq 1f
    call QueueDraw
1:  mov r24,r15
    subi r24,18
    cpi r24,5
    brne 2f
    ldi r24,1
2:  call GameBit
    lds r18,s240_cache+NES_CACHE_ZERO+54
    and r24,r18
    ldi r24,18
    breq .Lmove_due_enemy
.Lmove_due_death:
    ldi r24,6
.Lmove_due_enemy:
    std Y+6,r24
    std Y+7,r1
    mov r24,r16
    movw r22,r28
    clr r20
    call Pursuit
    mov r17,r24
    mov r24,r16
    movw r22,r28
    mov r20,r17
    call DemonFire
    tst r24
    breq .Lmove_obstruction
    rjmp .Lmove_stationary
.Lmove_due_block:
    std Y+6,r24
    std Y+7,r1
.Lmove_obstruction:
    ld r24,Y
    ldd r22,Y+1
    mov r20,r16
    mov r18,r15
    cpi r18,21
    brne 1f
    call MoveMask
    mov r18,r24
    mov r24,r16
    movw r22,r28
    mov r20,r17
    call Lobber
    mov r17,r24
    rjmp .Lmove_displacement
1:  mov r18,r17
    call MoveMaskForDirection
    mov r22,r17
    call ClearDirection
    mov r17,r24
    mov r18,r15
    cpi r18,3
    brne .Lmove_contact_test
    cpi r17,8
    brlo 1f
    rjmp .Lmove_displacement
1:
    call QueueDraw
    rjmp .Lmove_displacement
.Lmove_contact_test:
    cpi r18,18
    brne 1f
    rjmp .Lmove_displacement
1:
    cpi r17,8
    brlo .Lmove_near
    cpi r18,24
    breq .Lmove_near
    cpi r18,22
    breq .Lmove_near
    rjmp .Lmove_displacement
.Lmove_near:
    movw r24,r28
    call NearTarget
    tst r24
    brne 1f
    rjmp .Lmove_displacement
1:
    mov r18,r15
    cpi r18,22
    brne 1f
    ldd r24,Y+4
    andi r24,127
    std Y+4,r24
1:  cpi r18,24
    brne .Lmove_enabled
    ldd r24,Y+4
    tst r24
#if GAUNTLET_DIAGNOSTICS
    brne 2f
    mov r24,r16
    movw r22,r28
    call Remove
    rjmp .Lmove_return
2:
#else
    breq .Lmove_remove
#endif
    dec r24
    std Y+4,r24
    ldi r24,16
    std Y+6,r24
    std Y+7,r1
.Lmove_enabled:
    lds r24,player_enabled
    tst r24
    brne .Lmove_health
.Lmove_remove:
    mov r24,r16
    movw r22,r28
    call Remove
#if GAUNTLET_DIAGNOSTICS
    rcall .Lmove_contact_count
#endif
    rjmp .Lmove_return
.Lmove_health:
    lds r24,player_health
    lds r25,player_health+1
    or r24,r25
    brne 1f
    rjmp .Lmove_stationary
1:
    lds r24,player_invulnerable
    tst r24
    breq 1f
    rjmp .Lmove_stationary
1:
    lds r24,player_effects
    sbrc r24,5
    rjmp .Lmove_stationary
    ldi r24,4
    mov r18,r15
    cpi r18,24
    breq .Lmove_damage
    ldd r24,Y+4
    clr r25
    sbiw r24,1
    .rept 3
    lsl r24
    rol r25
    .endr
    lds r18,player_upgrades
    lsr r18
    lsr r18
    lsr r18
    lds r20,player_class
    or r18,r20
    andi r18,7
    add r24,r18
    adc r25,r1
    subi r24,lo8(-16352)
    sbci r25,hi8(-16352)
    call SpiReadByte0
    mov r18,r15
    cpi r18,22
    brne 1f
    subi r24,-5
1:  cpi r18,23
    brne .Lmove_damage
    lsl r24
.Lmove_damage:
    lds r22,player_health
    lds r23,player_health+1
    sub r22,r24
    sbc r23,r1
    brsh 1f
    clr r22
    clr r23
1:  sts player_health,r22
    sts player_health+1,r23
#if GAUNTLET_DIAGNOSTICS
    ldi r24,1
    sts player_dirty,r24
    lds r24,player_hits
    lds r25,player_hits+1
    adiw r24,1
    sts player_hits,r24
    sts player_hits+1,r25
    rcall .Lmove_contact_count
#endif
    movw r24,r22
    call GameHurtVoice
    ldi r24,0x1b
    call GameSound
    rjmp .Lmove_stationary
.Lmove_displacement:
    cpi r17,8
    brlo 1f
    rjmp .Lmove_stationary
1:
    mov r24,r16
    ld r22,Y
    call ObjectUnlink
    ld r24,Y
    ldd r22,Y+1
    clr r20
    call Occupy
    ld r24,Y
    ldd r22,Y+1
    mov r18,r15
    cpi r18,22
    brne 1f
    call LevelRestore
    rjmp 2f
1:  ldi r30,lo8(.Lmove_exposed)
    ldi r31,hi8(.Lmove_exposed)
    add r30,r17
    adc r31,r1
    lpm r20,Z
    call LevelRestorePart
2:  ldi r30,lo8(dx)
    ldi r31,hi8(dx)
    add r30,r17
    adc r31,r1
    lpm r18,Z
    ld r24,Y
    add r24,r18
    andi r24,63
    st Y,r24
    ldi r30,lo8(dy)
    ldi r31,hi8(dy)
    add r30,r17
    adc r31,r1
    lpm r18,Z
    ldd r24,Y+1
    add r24,r18
    std Y+1,r24
    mov r24,r16
    ld r22,Y
    call ObjectInsert
    std Y+3,r17
    ldd r24,Y+5
    andi r24,252
    ori r24,1
    std Y+5,r24
    ld r24,Y
    ldd r22,Y+1
    mov r20,r16
    inc r20
    call Occupy
    mov r18,r15
    cpi r18,22
    brne .Lmove_draw_moved
    mov r24,r16
    swap r24
    andi r24,128
    lds r18,game_frame
    lsl r18
    andi r18,128
    eor r24,r18
    ldd r18,Y+4
    eor r24,r18
    std Y+4,r24
    sbrs r24,7
    rjmp .Lmove_draw_moved
    ldd r24,Y+5
    andi r24,254
    std Y+5,r24
.Lmove_draw_moved:
    ldd r24,Y+5
    sbrc r24,0
    rcall .Lmove_draw
#if GAUNTLET_DIAGNOSTICS
    lds r24,monster_moves
    lds r25,monster_moves+1
    adiw r24,1
    sts monster_moves,r24
    sts monster_moves+1,r25
#endif
    rjmp .Lmove_store
.Lmove_stationary:
    mov r18,r15
    cpi r18,22
    breq .Lmove_show
    ldd r24,Y+5
    sbrs r24,0
    rjmp .Lmove_draw_still
    subi r18,18
    cpi r18,6
    brsh .Lmove_store
    lds r18,monster_animation_phase
    eor r24,r18
    sbrs r24,2
    rjmp .Lmove_store
    rjmp .Lmove_draw_still
.Lmove_show:
    ldd r24,Y+4
    andi r24,127
    std Y+4,r24
.Lmove_draw_still:
    rcall .Lmove_draw
    ldd r24,Y+5
    ori r24,1
    std Y+5,r24
.Lmove_store:
    mov r24,r16
    movw r22,r28
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    jmp PutMotion
.Lmove_return:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    ret
.Lmove_draw:
    ld r24,Y
    ldd r22,Y+1
    mov r20,r15
    ldd r18,Y+3
    call LevelMonster
    ldd r24,Y+5
    andi r24,251
    lds r18,monster_animation_phase
    or r24,r18
    std Y+5,r24
    ret
#if GAUNTLET_DIAGNOSTICS
.Lmove_contact_count:
    lds r24,monster_contacts
    lds r25,monster_contacts+1
    adiw r24,1
    sts monster_contacts,r24
    sts monster_contacts+1,r25
    ret
#endif
.size Move,.-Move
.section .progmem.move,"a",@progbits
.Lmove_exposed: .byte 3,7,5,13,12,14,10,11
#endif
