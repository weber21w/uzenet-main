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
    push r16
    push r17
    push r28
    push r29
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    sbiw r28,4
    in r0,_SFR_IO_ADDR(SREG)
    cli
    out _SFR_IO_ADDR(SPH),r29
    out _SFR_IO_ADDR(SREG),r0
    out _SFR_IO_ADDR(SPL),r28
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
    /* Loop over secondary active seats 1..3 in player_mask.
     * Skip completely (0 SPI!) whenever other[i].effects0 == 0. */
    lds r17,player_mask
    lsr r17
    clr r16
.Leffect_other_loop:
    tst r17
    brne 1f
    rjmp .Leffect_return
1:  lsr r17
    brcs 1f
    rjmp .Leffect_other_next
1:  ldi r30,lo8(other)
    ldi r31,hi8(other)
    add r30,r16
    adc r31,r1
    ldd r22,Z+15
    tst r22
    brne 1f
    rjmp .Leffect_other_next
1:  lds r18,health_clock
    lds r19,game_frame
    andi r19,7
    tst r18
    breq .Leffect_other_spi
    tst r19
    breq .Leffect_other_spi
    /* Fast pure-SRAM drain path (59/60 frames when not on 8-frame expire tick). */
    ldd r20,Z+10
    ldd r21,Z+14
    or r20,r21
    breq 1f
    rjmp .Leffect_other_next
1:  adiw r30,4
    sbrc r22,6
    rjmp 2f
    cpi r18,30
    breq 1f
    rjmp .Leffect_other_next
1:  sbrs r22,5
    rjmp .Leffect_other_next
2:  ld r24,Z
    ldd r25,Z+1
    sbiw r24,0
    brne 1f
    rjmp .Leffect_other_next
1:  sbiw r24,1
    st Z,r24
    std Z+1,r25
    rjmp .Leffect_other_next
.Leffect_other_spi:
    /* Read repellent_time + effects[1..2] (3 bytes) from OTHER_COLD_SPI+10..12. */
    std Y+1,r22
    mov r24,r16
    ori r24,lo8(129408-65536+10)
    ldi r25,hi8(129408-65536)
    movw r22,r28
    subi r22,-2
    sbci r23,-1
    ldi r20,3
    call SpiReadSmall1
    /* Stack layout: Y+1=effects0, Y+2=repellent_time, Y+3=effects[1], Y+4=effects[2].
     * Shift Y+1 -> Y+2 so Y+2..4 is effects[0..2] contiguous for .Leffect_clock_one! */
    ldd r21,Y+2
    ldd r22,Y+1
    std Y+2,r22
    movw r26,r28
    adiw r26,2
    ldi r30,lo8(other)
    ldi r31,hi8(other)
    add r30,r16
    adc r31,r1
    ldd r20,Z+10
    ldd r24,Z+14
    or r20,r24
    adiw r30,4
    lds r18,health_clock
    lds r19,game_frame
    andi r19,7
    rcall .Leffect_clock_one
    /* Store updated effects0 back to SRAM other[i]+15. */
    ldd r22,Y+2
    ldi r30,lo8(other+15)
    ldi r31,hi8(other+15)
    add r30,r16
    adc r31,r1
    st Z,r22
    /* If health_clock == 0, write decremented effects[1..2] back to SPI cold+11..12. */
    lds r18,health_clock
    tst r18
    brne .Leffect_other_next
    mov r24,r16
    ori r24,lo8(129408-65536+11)
    ldi r25,hi8(129408-65536)
    movw r22,r28
    subi r22,-3
    sbci r23,-1
    ldi r20,2
    call SpiWriteSmall1
.Leffect_other_next:
    subi r16,-16
    rjmp .Leffect_other_loop
.Leffect_return:
    adiw r28,4
    in r0,_SFR_IO_ADDR(SREG)
    cli
    out _SFR_IO_ADDR(SPH),r29
    out _SFR_IO_ADDR(SREG),r0
    out _SFR_IO_ADDR(SPL),r28
    pop r29
    pop r28
    pop r17
    pop r16
    ret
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
