#include "nes-cache.h"
/* Kind 25: same phase, drain and ordered world mutations as slime.inc.
 * Four saved bytes; no local frame. r17=slot, r16=direction, Y=Monster. */
#if !GAUNTLET_C_REFERENCE
.section .text.Slime,"ax",@progbits
.global Slime
.type Slime,@function
Slime:
    push r16
    push r17
    push r28
    push r29
    mov r17,r24
    movw r28,r22
    ldi r20,1
    call Pursuit
    mov r16,r24
    ldd r18,Y+4
    sbrc r18,7
    rjmp .Lslime_drain
    cpi r25,9
    brlo .Lslime_drain
    mov r24,r18
    andi r24,24
#if GAUNTLET_DIAGNOSTICS
    brne 1f
    rjmp .Lslime_choose
1:  cpi r24,24
    brne 2f
    rjmp .Lslime_rest
2:
#else
    breq .Lslime_choose
    cpi r24,24
    breq .Lslime_rest
#endif
    rjmp .Lslime_advance
.Lslime_drain:
    sbrc r18,7
    rjmp 1f
    ldi r30,lo8(.Lslime_health)
    ldi r31,hi8(.Lslime_health)
    lds r18,player_class
    add r30,r18
    adc r31,r1
    lpm r18,Z
1:  andi r18,127
    brne 2f
    mov r24,r17
    movw r22,r28
    call Remove
    ldi r24,0x1b
    call GameSound
    rjmp .Lslime_done
2:  dec r18
    ori r18,128
    std Y+4,r18
    cpi r25,9
    brsh .Lslime_rest
    lds r24,player_health
    lds r25,player_health+1
    mov r18,r24
    or r18,r25
    breq 3f
    lds r18,player_invulnerable
    tst r18
    brne 3f
    lds r18,player_effects
    sbrc r18,5
    rjmp 3f
    sbiw r24,1
    sts player_health+1,r25
    sts player_health,r24
#if GAUNTLET_DIAGNOSTICS
    ldi r18,1
    sts player_dirty,r18
    lds r24,player_hits
    lds r25,player_hits+1
    adiw r24,1
    sts player_hits+1,r25
    sts player_hits,r24
#endif
3:  ldi r24,8
    std Y+6,r24
    std Y+7,r1
    lds r18,game_frame
    andi r18,4
    eor r16,r18
    std Y+3,r16
    ldi r24,0x1b
    call GameSound
    rjmp .Lslime_store
.Lslime_rest:
    std Y+4,r1
    ldi r16,8
    ldi r24,12
    rjmp .Lslime_pose
.Lslime_choose:
    lds r18,previous
    lds r19,player_buttons+2
    eor r18,r19
    clr r19
    sbrc r18,7
    ori r19,1
    sbrc r18,6
    ori r19,2
    sbrc r18,5
    ori r19,4
    eor r16,r19
    lds r18,game_frame+1
    eor r16,r18
    lds r18,s240_cache+NES_CACHE_ZERO+13
    eor r16,r18
    eor r16,r17
    andi r16,7
    ld r24,Y
    ldd r22,Y+1
    mov r20,r17
#if GAUNTLET_TAS_COMPAT
    call MoveMask
#else
    mov r18,r16
    call MoveMaskForDirection
#endif
    mov r22,r16
    call ClearDirection
    cpi r24,8
    breq .Lslime_rest
    mov r16,r24
    subi r24,-8
    std Y+4,r24
    andi r16,3
    ldi r24,4
    rjmp .Lslime_pose
.Lslime_advance:
    mov r16,r18
    andi r16,7
    subi r18,-8
    std Y+4,r18
    ldi r18,4
    std Y+6,r18
    std Y+7,r1
    mov r18,r16
    andi r18,3
    std Y+3,r18
    cpi r24,8
    brne .Lslime_store
    ori r18,4
    std Y+3,r18
    mov r24,r17
    ld r22,Y
    call ObjectUnlink
    ld r24,Y
    ldd r22,Y+1
    clr r20
    call Occupy
    ld r24,Y
    ldd r22,Y+1
    call LevelRestore
    ldi r30,lo8(dx)
    ldi r31,hi8(dx)
    add r30,r16
    adc r31,r1
    lpm r18,Z
    ld r24,Y
    add r24,r18
    andi r24,63
    st Y,r24
    ldi r30,lo8(dy)
    ldi r31,hi8(dy)
    add r30,r16
    adc r31,r1
    lpm r18,Z
    ldd r24,Y+1
    add r24,r18
    std Y+1,r24
    mov r24,r17
    ld r22,Y
    call ObjectInsert
    ld r24,Y
    ldd r22,Y+1
    mov r20,r17
    inc r20
    call Occupy
#if GAUNTLET_DIAGNOSTICS
    lds r24,monster_moves
    lds r25,monster_moves+1
    adiw r24,1
    sts monster_moves+1,r25
    sts monster_moves,r24
#endif
    rjmp .Lslime_store
.Lslime_pose:
    std Y+3,r16
    std Y+6,r24
    std Y+7,r1
.Lslime_store:
    mov r24,r17
    movw r22,r28
    call PutMotion
.Lslime_done:
    pop r29
    pop r28
    pop r17
    pop r16
    ret
.size Slime,.-Slime
.section .progmem.slime,"a",@progbits
.Lslime_health:
    .byte 48,42,60,54
#endif
