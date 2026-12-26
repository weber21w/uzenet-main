/* Shared ten-shot pass. Six flat/dragon shots and four NES lobber slots.
 * C reference stays in monsters.c for C_REFERENCE comparisons. */
#include "nes-cache.h"
#if !GAUNTLET_C_REFERENCE
#ifndef GAUNTLET_DEADLINE_YIELD
#define GAUNTLET_DEADLINE_YIELD (!GAUNTLET_TAS_COMPAT)
#endif
.section .text.FireballsTick,"ax",@progbits
.global FireballsTick
.type FireballsTick,@function
FireballsTick:
#if !GAUNTLET_TAS_COMPAT
    /* Fast exit when all 6 flat fireballs and all 4 lobber shots are inactive. */
    lds r18,nes_cache_live
    tst r18
    breq .Lfb_enter
    lds r19,fireball_active_mask
    tst r19
    brne .Lfb_enter
    lds r20,s240_cache+NES_CACHE_LOB+(0x39-0x1f)+0
    lds r21,s240_cache+NES_CACHE_LOB+(0x39-0x1f)+1
    and r20,r21
    lds r21,s240_cache+NES_CACHE_LOB+(0x39-0x1f)+2
    and r20,r21
    lds r21,s240_cache+NES_CACHE_LOB+(0x39-0x1f)+3
    and r20,r21
    sbrs r20,7
    rjmp .Lfb_enter
    tst r24
    brne 1f
    sts render_enemy_shots,r1
1:  ret
.Lfb_enter:
#endif
    ldi r26,6
    clr r27
    ldi r30,lo8(pm(.Lfb_begin))
    ldi r31,hi8(pm(.Lfb_begin))
    jmp __prologue_saves__+20
.Lfb_begin:
    mov r17,r24
    clr r16
#if GAUNTLET_DEADLINE_YIELD || !defined(GAUNTLET_DEADLINE_YIELD)
    tst r17
    brne 1f
    sts render_enemy_shots,r1
1:
#endif
.Lfb_loop:
#if !GAUNTLET_TAS_COMPAT
    /* Skip FireballGet call completely for inactive flat/lobber slots. */
    cpi r16,6
    brsh .Lfb_check_lob
    lds r19,fireball_active_mask
    tst r19
    brne 1f
    ldi r16,6
    rjmp .Lfb_check_lob
1:  ldi r18,1
    mov r20,r16
    rjmp 3f
2:  lsl r18
3:  dec r20
    brpl 2b
    and r19,r18
    brne .Lfb_load
    rjmp .Lfb_next
.Lfb_check_lob:
    lds r19,nes_cache_live
    tst r19
    breq .Lfb_load
    ldi r26,lo8(s240_cache+NES_CACHE_LOB+(0x39-0x1f)+9)
    sub r26,r16
    ldi r27,hi8(s240_cache+NES_CACHE_LOB)
    ld r18,X
    sbrs r18,7
    rjmp .Lfb_load
    rjmp .Lfb_next
.Lfb_load:
#endif
    mov r24,r16
    movw r22,r28
    subi r22,-1
    sbci r23,-1
    call FireballGet
    ldd r24,Y+6
    tst r24
    brne 1f
    rjmp .Lfb_next
1:  tst r17
    breq .Lfb_collide
    cpi r16,6
    brlo .Lfb_flat_move
    ldi r24,9
    sub r24,r16
    call LobberAdvance
    rjmp .Lfb_next
.Lfb_flat_move:
    ldd r24,Y+5
    sbrs r24,7
    rjmp .Lfb_cardinal
    andi r24,3
    subi r24,-0x57
    mov r14,r24
    ldi r24,0x25
    add r24,r16
    mov r15,r24
    rcall .Lfb_velocity
    ldd r22,Y+1
    ldd r23,Y+2
    add r22,r24
    adc r23,r25
    std Y+1,r22
    std Y+2,r23
    ldi r24,4
    add r14,r24
    ldi r24,10
    add r15,r24
    rcall .Lfb_velocity
    rjmp .Lfb_move_y
.Lfb_cardinal:
    ldi r30,lo8(dx)
    ldi r31,hi8(dx)
    add r30,r24
    adc r31,r1
    rcall .Lfb_step
    ldd r22,Y+1
    ldd r23,Y+2
    add r22,r24
    adc r23,r25
    std Y+1,r22
    std Y+2,r23
    ldd r24,Y+5
    ldi r30,lo8(dy)
    ldi r31,hi8(dy)
    add r30,r24
    adc r31,r1
    rcall .Lfb_step
.Lfb_move_y:
    ldd r22,Y+3
    ldd r23,Y+4
    add r22,r24
    adc r23,r25
    std Y+3,r22
    std Y+4,r23
    rjmp .Lfb_store
.Lfb_collide:
#if GAUNTLET_DEADLINE_YIELD || !defined(GAUNTLET_DEADLINE_YIELD)
    lds r24,monster_tick
    eor r24,r16
    sbrc r24,0
    rjmp 1f
    ldi r24,1
    sts render_enemy_shots,r24
1:
#endif
    cpi r16,6
    brlo .Lfb_clip
    ldi r24,0x42
    sub r24,r16
    call LobRead
    cpi r24,6
    brlo .Lfb_clip
    rjmp .Lfb_next
.Lfb_clip:
    ldd r24,Y+2
    cpi r24,2
    brsh .Lfb_dead
    ldd r24,Y+3
    ldd r25,Y+4
    subi r24,lo8(480)
    sbci r25,hi8(480)
    brsh .Lfb_dead
    rcall .Lfb_xy
    mov r12,r24
    mov r13,r22
    call ProjectileInView
    tst r24
    breq .Lfb_dead
.Lfb_grid:
    mov r24,r12
    or r24,r13
    andi r24,7
    brne 1f
    rjmp .Lfb_next
1:  mov r24,r12
    mov r22,r13
    call ProjectileTerrain
    tst r24
    brne .Lfb_dead
    mov r24,r12
    mov r22,r13
    ldd r20,Y+6
    call ContactAt
    tst r24
    breq .Lfb_players
    mov r14,r24
    rcall .Lfb_kind
    mov r22,r24
    mov r24,r14
    call FireballContact
    tst r24
    breq .Lfb_players
.Lfb_dead:
    std Y+6,r1
    rjmp .Lfb_store
.Lfb_players:
    clr r15
.Lfb_player:
    mov r24,r15
    call GameBit
    lds r25,player_mask
    and r24,r25
    brne 1f
    rjmp .Lfb_player_skip
1:  mov r24,r15
    call PlayerActorSwap
.Lfb_health:
    lds r24,player_health
    lds r25,player_health+1
    or r24,r25
    brne 1f
    rjmp .Lfb_player_done
1:
    lds r24,player_px
    lds r25,player_px+1
    lsr r25
    ror r24
    mov r18,r12
    sub r18,r24
    cpi r18,9
#if GAUNTLET_DIAGNOSTICS
    brlo 1f
    rjmp .Lfb_player_done
1:
#else
    brsh .Lfb_player_done
#endif


    lds r24,player_py
    lds r25,player_py+1
    lsr r25
    ror r24
    mov r18,r13
    sub r18,r24
    cpi r18,9
#if GAUNTLET_DIAGNOSTICS
    brlo 1f
    rjmp .Lfb_player_done
1:
#else
    brsh .Lfb_player_done
#endif
    lds r24,player_invulnerable
    tst r24
    brne .Lfb_player_hit
    lds r24,player_effects
    sbrc r24,5
    rjmp .Lfb_player_hit
    rcall .Lfb_kind
    ldi r18,0
    cpi r24,26
    brne 1f
    ldi r18,16
1:  cpi r24,27
    brne 1f
    ldi r18,24
1:  cpi r24,21
    brne 1f
    ldi r18,8
1:  lds r24,player_class
    add r18,r24
    lds r24,player_upgrades
    sbrc r24,5
    subi r18,-4
    ldi r30,lo8(.Lfb_damage)
    ldi r31,hi8(.Lfb_damage)
    add r30,r18
    adc r31,r1
    lpm r18,Z
    lds r24,player_health
    lds r25,player_health+1
    sub r24,r18
    sbc r25,r1
    brsh 1f
    clr r24
    clr r25
1:  sts player_health,r24
    sts player_health+1,r25
#if GAUNTLET_DIAGNOSTICS
    ldi r18,1
    sts player_dirty,r18
#endif
#if GAUNTLET_DIAGNOSTICS
    lds r18,player_hits
    lds r19,player_hits+1
    subi r18,255
    sbci r19,255
    sts player_hits,r18
    sts player_hits+1,r19
#endif
    call GameHurtVoice
    ldi r24,0x1b
    call GameSound
.Lfb_player_hit:
    std Y+6,r1
.Lfb_player_done:
    mov r24,r15
    call PlayerActorSwap
.Lfb_player_skip:
    inc r15
    mov r24,r15
    cpi r24,4
    brsh .Lfb_store
    ldd r24,Y+6
    tst r24
    breq .Lfb_store
    rjmp .Lfb_player
.Lfb_store:
    mov r24,r16
    movw r22,r28
    subi r22,-1
    sbci r23,-1
    call FireballPut
.Lfb_next:
    inc r16
    cpi r16,10
    brsh 1f
    rjmp .Lfb_loop
1:  adiw r28,6
    ldi r30,8
    jmp __epilogue_restores__+20
.Lfb_xy:
    ldd r24,Y+1
    ldd r25,Y+2
    lsr r25
    ror r24
    ldd r22,Y+3
    ldd r23,Y+4
    lsr r23
    ror r22
    ret
.Lfb_kind:
    ldd r24,Y+6
    dec r24
    ldi r25,4
    jmp NesReadSlow
.Lfb_step:
    lpm r24,Z
    clr r25
    sbrc r24,7
    dec r25
    lsl r24
    rol r25
    ret
.Lfb_velocity:
    mov r24,r14
    call LobRead
    mov r12,r24
    mov r24,r15
    call LobRead
    mov r22,r12
    andi r22,252
    add r22,r24
    clr r13
    adc r13,r1
    mov r24,r15
    call LobWrite
    mov r24,r12
    andi r24,3
    sbrc r24,1
    ori r24,252
    add r24,r13
    clr r25
    sbrc r24,7
    dec r25
    lsl r24
    rol r25
    ret
.size FireballsTick,.-FireballsTick
.section .progmem.fireball_damage,"a",@progbits
.Lfb_damage:
    .byte 4,3,5,4,3,2,4,3,6,4,7,6,4,3,6,4
    .byte 12,10,15,13,9,7,12,10,19,16,23,21,15,13,19,17
#endif

/* NES $b0f7-$b113, shared by hero and enemy shots. Half-pixel centers;
 * co-op retains world-range shots instead of clipping to a single camera.
 * Preserve r19 and all saved registers for ShotsTick's hero selection. */
.section .text.ProjectileInView,"ax",@progbits
.global ProjectileInView
.type ProjectileInView,@function
ProjectileInView:
    lds r18,player_count
    cpi r18,1
    brne 1f
    lds r18,s240_cache+NES_CACHE_ZERO+56
    sub r24,r18
    subi r24,2
    cpi r24,126
    brsh 2f
    lds r18,s240_cache+NES_CACHE_ZERO+9
    sub r22,r18
    subi r22,2
    cpi r22,110
    brsh 2f
1:  ldi r24,1
    ret
2:  clr r24
    ret
.size ProjectileInView,.-ProjectileInView
