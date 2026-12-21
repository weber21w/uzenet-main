#include "nes-cache.h"
/* Shared foreground health/NMI clock. No renderer, SPI or IRQ changes. */
#if !GAUNTLET_TAS_COMPAT
.section .text.HealthTick,"ax",@progbits
.global HealthTick
.type HealthTick,@function
/* elapsed frames r24, including zero and all byte-sized lag intervals.
 * Leaf routine: only call-clobbered registers, no stack frame.
 * Zero-page queue head/tail use the same cached bytes as constant NesRead.
 * other field offsets are compile-time checked in monsters.c. */
HealthTick:
    mov r0,r24
    ldi r30,lo8(other)
    ldi r31,hi8(other)
    lds r18,health_clock
    tst r18
    breq .Lhealth_reset
    rjmp .Lhealth_phase
.Lhealth_reset:
    lds r19,player_transition
    cpi r19,1
    brne .Lhealth_primary
    lds r19,gauntlet_level_request
    cpi r19,100
    brsh .Lhealth_primary
    ldi r19,1
    sts arrival_health_due,r19
    rjmp .Lhealth_reload
.Lhealth_primary:
    lds r24,player_health
    lds r25,player_health+1
    sbiw r24,0
    breq .Lhealth_secondary
    lds r19,player_exit
    tst r19
    brne .Lhealth_secondary
    lds r19,player_teleport
    tst r19
    brne .Lhealth_secondary
    sbiw r24,1
    sts player_health+1,r25
    sts player_health,r24
#if GAUNTLET_DIAGNOSTICS
    ldi r19,1
    sts player_dirty,r19
#endif
.Lhealth_secondary:
    lds r19,player_count
    cpi r19,2
    brne .Lhealth_reload
    ldd r24,Z+4
    ldd r25,Z+5
    sbiw r24,0
    breq .Lhealth_reload
    ldd r19,Z+27
    tst r19
    brne .Lhealth_reload
    ldd r19,Z+30
    tst r19
    brne .Lhealth_reload
    sbiw r24,1
    std Z+5,r25
    std Z+4,r24
#if GAUNTLET_DIAGNOSTICS
    ldi r19,1
    std Z+22,r19
#endif
.Lhealth_reload:
    ldi r18,60
    lds r19,player_repellent_time
    tst r19
    breq .Lhealth_other_repellent
    dec r19
    sts player_repellent_time,r19
.Lhealth_other_repellent:
    ldd r19,Z+32
    tst r19
    breq .Lhealth_phase
    dec r19
    std Z+32,r19
.Lhealth_phase:
    lds r20,game_frame
    lds r21,game_frame+1
    mov r19,r20
    andi r19,7
    brne .Lhealth_frame
    lds r19,player_repellent_time
    tst r19
    brne .Lhealth_other_clear
    sts player_repellent,r1
.Lhealth_other_clear:
    ldd r19,Z+32
    tst r19
    brne .Lhealth_frame
    std Z+31,r1
.Lhealth_frame:
    add r20,r0
    adc r21,r1
    sts game_frame+1,r21
    sts game_frame,r20
    lds r20,s240_cache+NES_CACHE_ZERO+23
    lds r21,s240_cache+NES_CACHE_ZERO+22
    lds r19,monster_animation_clock
    lds r22,monster_animation_phase
    tst r0
    breq .Lhealth_done
.Lhealth_elapsed:
    dec r19
    brne .Lhealth_queue
    ldi r19,10
    ldi r25,4
    eor r22,r25
.Lhealth_queue:
    /* A reset clock suppresses the first NMI drain completely. Otherwise
     * retire min((head-tail)&15,5), with exact byte and ring wrapping. */
    cpi r18,60
    breq .Lhealth_countdown
    mov r23,r21
    sub r23,r20
    andi r23,15
    cpi r23,5
    brlo .Lhealth_drain
    ldi r23,5
.Lhealth_drain:
    add r20,r23
.Lhealth_countdown:
    andi r20,15
    tst r18
    breq .Lhealth_next
    dec r18
.Lhealth_next:
    dec r0
    brne .Lhealth_elapsed
.Lhealth_done:
    sts health_clock,r18
    sts monster_animation_clock,r19
    sts monster_animation_phase,r22
    sts s240_cache+NES_CACHE_ZERO+23,r20
    ret
.size HealthTick,.-HealthTick
#endif
