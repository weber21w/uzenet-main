#include <avr/io.h>
#include "nes-cache.h"
#if !GAUNTLET_TAS_COMPAT && !GAUNTLET_C_REFERENCE
.section .text.EffectPickup,"ax",@progbits
.global EffectPickup
.type EffectPickup,@function
EffectPickup:
    mov r19,r24
    subi r24,54
    cpi r24,6
    brsh .Lpickup_special
    call GameBit
    ldi r30,lo8(player_effects)
    ldi r31,hi8(player_effects)
    ld r18,Z
    or r18,r24
    st Z,r18
    ldi r22,11
    cpi r19,54
    brne 1f
    adiw r30,1
    rjmp .Lpickup_add
1:  cpi r19,55
    brne 1f
    ldi r24,1
    sts player_repellent,r24
    ldi r30,lo8(player_repellent_time)
    ldi r31,hi8(player_repellent_time)
    rjmp .Lpickup_add
1:  cpi r19,58
    brne 1f
    adiw r30,3
    rjmp .Lpickup_add
1:  cpi r19,59
    brne .Lpickup_equipped
    andi r18,191
    st Z,r18
    adiw r30,2
    ldi r22,60
.Lpickup_add:
    ld r24,Z
    add r24,r22
    st Z,r24
.Lpickup_equipped:
    ldi r24,16
    ret
.Lpickup_special:
    cpi r19,70
    brne 1f
    lds r18,player_effects
    ldi r24,255
    sbrc r18,5
    ret
    ori r18,64
    sts player_effects,r18
    lds r18,player_effects+2
    subi r18,-2
    sts player_effects+2,r18
    ldi r24,18
    ret
1:  clr r24
    cpi r19,63
    brne 2f
    lds r18,s240_cache+NES_CACHE_ZERO+53
    ori r18,32
    sts s240_cache+NES_CACHE_ZERO+53,r18
    ldi r24,19
2:  ret
.size EffectPickup,.-EffectPickup
#endif
/* Add the original poison/amulet drain before the normal health-clock pass.
 * Timers decrement only at its zero boundary; flags clear every eight ticks.
 * Both contexts are addressed directly, without swapping player state. */
.section .text.EffectsClock,"ax",@progbits
.global EffectsClock
.type EffectsClock,@function
EffectsClock:
    lds r18,health_clock
    lds r19,game_frame
    andi r19,7
    ldi r26,lo8(player_effects)
    ldi r27,hi8(player_effects)
    ldi r30,lo8(player_health)
    ldi r31,hi8(player_health)
    lds r20,player_exit
    lds r21,player_teleport
    or r20,r21
    lds r21,player_repellent_time
    rcall .Leffect_clock_one
    lds r24,player_count
    cpi r24,2
    brne .Leffect_clock_done
    ldi r26,lo8(other+33)
    ldi r27,hi8(other+33)
    ldi r30,lo8(other+4)
    ldi r31,hi8(other+4)
    lds r20,other+27
    lds r21,other+30
    or r20,r21
    lds r21,other+32
    rjmp .Leffect_clock_one
.Leffect_clock_done:
    ret
.Leffect_clock_one:
    ld r22,X
    tst r18
    breq .Leffect_timers
    tst r20
    brne .Leffect_expire
    sbrc r22,6
    rjmp .Leffect_drain
    cpi r18,30
    brne .Leffect_expire
    sbrs r22,5
    rjmp .Leffect_expire
.Leffect_drain:
    ld r24,Z
    ldd r25,Z+1
    sbiw r24,0
    breq .Leffect_expire
    sbiw r24,1
    st Z,r24
    std Z+1,r25
    rjmp .Leffect_expire
.Leffect_timers:
    cpse r21,r1
    dec r21
    adiw r26,1
    ld r24,X
    cpse r24,r1
    dec r24
    st X+,r24
    ld r24,X
    cpse r24,r1
    dec r24
    st X,r24
    sbiw r26,2
.Leffect_expire:
    tst r19
    brne .Leffect_clock_done
    tst r21
    brne 3f
    andi r22,253
3:  adiw r26,1
    ld r24,X+
    cpse r24,r1
    rjmp 1f
    andi r22,254
1:  ld r24,X
    cpse r24,r1
    rjmp 2f
    andi r22,159
2:  sbiw r26,2
    st X,r22
    ret
.size EffectsClock,.-EffectsClock
