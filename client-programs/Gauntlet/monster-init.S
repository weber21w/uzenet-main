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
    ldi r24,lo8(monsters_clear)
    ldi r25,hi8(monsters_clear)
    ldi r22,22+12*GAUNTLET_DIAGNOSTICS
    call ClearFields
    ldi r24,1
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
    clr r16
.Linit_new_hero:
    tst r16
    breq 1f
    call PlayerSwap
1:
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
    tst r16
    breq 1f
    call PlayerSwap
1:  inc r16
    lds r24,player_count
    cp r16,r24
    brlo .Linit_new_hero
    cpi r24,1
    brne .Linit_arrival
    ldi r24,lo8(monsters_clear_idle)
    ldi r25,hi8(monsters_clear_idle)
    ldi r22,1
    call ClearFields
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
    lds r24,player_count
    cpi r24,2
    brne .Linit_other
    ldi r30,lo8(other+4)
    ldi r31,hi8(other+4)
    rcall .Linit_drain
.Linit_other:
    sts arrival_health_due,r1
    lds r24,player_count
    cpi r24,2
    brne 1f
    ldi r24,lo8(monsters_clear_other)
    ldi r25,hi8(monsters_clear_other)
    ldi r22,10
    call ClearFields
1:  clr r24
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
    lds r24,other+33
    andi r24,251
    sts other+33,r24
    sts player_transition,r1
    lds r24,player_health
    lds r25,player_health+1
    or r24,r25
    ldi r18,0
    brne 1f
    inc r18
1:  lds r24,player_count
    cpi r24,2
    brne 1f
    lds r24,other+4
    lds r25,other+5
    or r24,r25
    brne 1f
    ori r18,2
1:  sts dead_players,r18
    ldi r24,lo8(120224)
    ldi r25,hi8(120224)
    ldi r22,15
    call SpiClear1
    ldi r24,lo8(120160)
    ldi r25,hi8(120160)
    ldi r22,36
    call SpiClear1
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
    lds r24,player_count
    cpi r24,2
    brne 1f
    ldi r30,lo8(other)
    ldi r31,hi8(other)
    st Z+,r20
    st Z+,r21
    st Z+,r22
    st Z+,r23
    std Z+10,r18
    std Z+11,r19
1:  lds r24,player_enabled
    tst r24
    breq .Linit_boss
    clr r24
    call CameraUpdate
    ldi r26,lo8(s240_x)
    ldi r27,hi8(s240_x)
    ldi r30,lo8(other+10)
    ldi r31,hi8(other+10)
    ldi r24,4
2:  ld r18,X+
    st Z+,r18
    dec r24
    brne 2b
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
