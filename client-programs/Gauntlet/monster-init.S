#include "nes-cache.h"
#ifndef GAUNTLET_DEADLINE_YIELD
#define GAUNTLET_DEADLINE_YIELD 1
#endif
#if !GAUNTLET_TAS_COMPAT && !GAUNTLET_C_REFERENCE && !GAUNTLET_STRESS_TEST && !GAUNTLET_PASSWORDS
.section .text.MonstersInit,"ax",@progbits
.global MonstersInit
.type MonstersInit,@function
MonstersInit:
    push r16
    push r17
    ldi r24,lo8(monsters_clear)
    ldi r25,hi8(monsters_clear)
    ldi r22,22+12*GAUNTLET_DIAGNOSTICS
    call ClearFields
    /* Offline mode: sync player_mask = (1 << player_count) - 1. */
    lds r24,gauntlet_online
    tst r24
    brne 1f
    lds r24,player_count
    call GameBit
    dec r24
    sts player_mask,r24
1:  ldi r24,1
    call NesCache
    ldi r24,lo8(11823)
    ldi r25,hi8(11823)
    call SpiReadByte0
    sts monster_animation_clock,r24
    ldi r24,127
    sts monster_cursor,r24
    sts s240_cache+NES_CACHE_ZERO+46,r1
    sts s240_cache+NES_CACHE_ZERO+47,r1
    sts s240_cache+NES_CACHE_ZERO+22,r1
    sts s240_cache+NES_CACHE_ZERO+23,r1
    sts s240_cache+NES_CACHE_ZERO+4,r1
    lds r24,player_transition
    tst r24
    brne .Linit_arrival
    call GetVsyncCounter
    sts game_frame,r24
    sts game_frame+1,r25
    ldi r24,59
    sts health_clock,r24
    /* Initialize all 4 player slots: active slots get HeroHealth + clear_new;
     * inactive slots get zeroed hot+cold contexts (preserving selected class). */
    clr r16
    lds r17,player_mask
.Linit_new_hero:
    lsr r17
    brcc .Linit_idle_slot
    mov r24,r16
    call PlayerSwap
#if GAUNTLET_TEST_PRESET
    ldi r24,lo8(9999)
    ldi r25,hi8(9999)
#else
    lds r24,player_class
    clr r22
    call HeroHealth
#endif
    sts player_health,r24
    sts player_health+1,r25
    ldi r24,lo8(monsters_clear_new)
    ldi r25,hi8(monsters_clear_new)
    ldi r22,4
    call ClearFields
#if GAUNTLET_TEST_PRESET
    ldi r24,9
    sts player_bombs,r24
#endif
    mov r24,r16
    call PlayerSwap
    rjmp .Linit_new_next
.Linit_idle_slot:
    tst r16
    breq .Linit_new_next
    mov r24,r16
    dec r24
    swap r24
    ldi r30,lo8(other)
    ldi r31,hi8(other)
    add r30,r24
    adc r31,r1
    ldd r18,Z+11
    ldi r19,16
1:  st Z+,r1
    dec r19
    brne 1b
    sbiw r30,5
    st Z,r18
    ori r24,lo8(129408-65536)
    ldi r25,hi8(129408-65536)
    ldi r22,16
    call SpiClear1
.Linit_new_next:
    inc r16
    cpi r16,4
    brlo .Linit_new_hero
.Linit_arrival:
    lds r24,player_transition
    tst r24
    breq .Linit_other
    lds r24,arrival_health_due
    tst r24
    breq .Linit_other
    ldi r30,lo8(player_health)
    ldi r31,hi8(player_health)
    rcall .Linit_drain
    lds r17,player_mask
    lsr r17
    ldi r30,lo8(other+4)
    ldi r31,hi8(other+4)
.Linit_arr_loop:
    tst r17
    breq .Linit_other
    lsr r17
    brcc 1f
    rcall .Linit_drain
1:  adiw r30,16
    rjmp .Linit_arr_loop
.Linit_other:
    sts arrival_health_due,r1
    /* Clear per-level transient fields on slots 1..3 (hot + cold) and ricochet bit. */
    lds r17,player_mask
    lsr r17
    clr r16
.Linit_clear_slot:
    inc r16
    cpi r16,4
    brsh .Linit_room_timer
    lsr r17
    brcc .Linit_clear_slot
    mov r24,r16
    dec r24
    swap r24
    ldi r30,lo8(other)
    ldi r31,hi8(other)
    add r30,r24
    adc r31,r1
    std Z+8,r1
    std Z+9,r1
    std Z+10,r1
    std Z+14,r1
    ldd r18,Z+15
    andi r18,251
    std Z+15,r18
    /* Clear direction, attack, moves(2) at cold+0..3 and bomb_held at cold+9. */
    ori r24,lo8(129408-65536)
    ldi r25,hi8(129408-65536)
    ldi r22,4
    push r24
    call SpiClear1
    pop r24
    subi r24,-9
    ldi r25,hi8(129408-65536)
    clr r22
    call SpiWriteByte1
    rjmp .Linit_clear_slot
.Linit_room_timer:
    clr r24
    clr r25
    lds r18,s240_cache+NES_CACHE_ZERO+52
    sbrs r18,4
    rjmp 1f
    ldi r24,lo8(1800)
    ldi r25,hi8(1800)
1:  sts room_frames,r24
    sts room_frames+1,r25
    lds r24,player_effects
    andi r24,251
    sts player_effects,r24
    sts player_transition,r1
    /* Compute dead_players bitmask across all active seats 0..3. */
    clr r16
    lds r17,player_mask
    clr r18
    ldi r19,1
    ldi r30,lo8(other+4)
    ldi r31,hi8(other+4)
.Linit_dead_loop:
    lsr r17
    brcc .Linit_dead_next
    tst r16
    brne 1f
    lds r24,player_health
    lds r25,player_health+1
    rjmp 2f
1:  ld r24,Z
    ldd r25,Z+1
2:  or r24,r25
    brne .Linit_dead_next
    or r18,r19
.Linit_dead_next:
    tst r16
    breq 3f
    adiw r30,16
3:  lsl r19
    inc r16
    tst r17
    brne .Linit_dead_loop
    sts dead_players,r18
    /* Clear 4 sacks + upgrades + sack_active (120196..120224, 29B), wall queue (120236..120238, 3B), fireballs (120160..120195, 36B). */
    ldi r24,lo8(120160)
    ldi r25,hi8(120160)
    ldi r22,65
    call SpiClear1
    ldi r24,lo8(120236)
    ldi r25,hi8(120236)
    ldi r22,3
    call SpiClear1
    sts fireball_active_mask,r1
#if GAUNTLET_DEADLINE_YIELD
    sts render_enemy_shots,r1
#endif
    lds r18,player_x
    lds r19,player_y
    ldi r24,8
    mul r18,r24
    movw r20,r0
    mul r19,r24
    movw r22,r0
    clr r1
    sts player_px,r20
    sts player_px+1,r21
    sts player_py,r22
    sts player_py+1,r23
    /* Copy level spawn coordinates into all active secondary slots 1..3. */
    lds r17,player_mask
    lsr r17
    ldi r30,lo8(other)
    ldi r31,hi8(other)
.Linit_spawn_loop:
    tst r17
    breq .Linit_camera
    lsr r17
    brcc 1f
    st Z,r20
    std Z+1,r21
    std Z+2,r22
    std Z+3,r23
    std Z+6,r18
    std Z+7,r19
1:  adiw r30,16
    rjmp .Linit_spawn_loop
.Linit_camera:
    lds r24,player_enabled
    tst r24
    breq .Linit_boss
    clr r24
    call CameraUpdate
.Linit_boss:
    lds r24,gauntlet_level
    cpi r24,99
    brne 1f
    ldi r16,0x39
2:  mov r24,r16
    ldi r22,128
    call LobWrite
    inc r16
    cpi r16,0x3d
    brlo 2b
1:  ldi r24,128
    sts bomb_cursor,r24
    ldi r24,lo8(11817)
    ldi r25,hi8(11817)
    call SpiReadByte0
    sts monster_active,r24
#if GAUNTLET_DIAGNOSTICS
    sts monster_peak,r24
#endif
    ldi r24,lo8(11832)
    ldi r25,hi8(11832)
    call SpiReadByte0
    sts plate_present,r24
    clr r24
    pop r17
    pop r16
    jmp NesCache
.Linit_drain:
    ld r24,Z+
    ld r25,Z
    mov r18,r24
    or r18,r25
    breq 1f
    sbiw r24,1
    st Z,r25
    st -Z,r24
1:  ret
.size MonstersInit,.-MonstersInit
#endif
