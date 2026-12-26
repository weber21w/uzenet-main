#include <avr/io.h>
/* Two player shots: half-pixel steps, original corner selection and work gate.
 * r8 effects, r9 damage, r10 wall, r11 object, r13:r12 x, r15:r14 y,
 * r16 work, r17 slot, Y shot pointer. No local read buffers. */
#if !GAUNTLET_C_REFERENCE
.section .text.ShotsTick,"ax",@progbits
.global ShotsTick
.type ShotsTick,@function
ShotsTick:
    lds r24,shots+5
    lds r25,shots+11
    or r24,r25
    lds r25,shots+17
    or r24,r25
    lds r25,shots+23
    or r24,r25
    brne 1f
    ret
1:  clr r26
    clr r27
    ldi r30,lo8(pm(.Lshots_start))
    ldi r31,hi8(pm(.Lshots_start))
    jmp __prologue_saves__+12
.Lshots_start:
    ldi r28,lo8(shots)
    ldi r29,hi8(shots)
    clr r16
    clr r17
.Lshots_loop:
    ldd r24,Y+5
    tst r24
    brne 1f
    rjmp .Lshots_next
1:  lds r18,player_count
    cpi r18,1
    breq .Lshots_primary
    dec r24
    std Y+5,r24
    brne 1f
    rjmp .Lshots_next
1:
    tst r17
    breq .Lshots_primary
    mov r18,r17
    dec r18
    swap r18
    ldi r30,lo8(other)
    ldi r31,hi8(other)
    add r30,r18
    adc r31,r1
    ldd r19,Z+11
    ldd r20,Z+12
    ldd r8,Z+15
    rjmp .Lshots_strength
.Lshots_primary:
    lds r19,player_class
    lds r20,player_upgrades
    lds r8,player_effects
.Lshots_strength:
    ldi r30,lo8(hero_shot)
    ldi r31,hi8(hero_shot)
    add r30,r19
    adc r31,r1
    lpm r9,Z
    lsr r20
    andi r20,1
    add r9,r20
.Lshots_move:
    ldd r18,Y+4
    ldi r30,lo8(dx)
    ldi r31,hi8(dx)
    rcall .Lshots_delta
    ld r12,Y
    ldd r13,Y+1
    add r12,r24
    adc r13,r25
    ldi r30,lo8(dy)
    ldi r31,hi8(dy)
    rcall .Lshots_delta
    ldd r14,Y+2
    ldd r15,Y+3
    add r14,r24
    adc r15,r25
    ldi r24,lo8(509)
    ldi r25,hi8(509)
    cp r12,r24
    cpc r13,r25
    brsh .Lshots_outside
    subi r24,32
    cp r14,r24
    cpc r15,r25
    brlo .Lshots_bounds_ok
.Lshots_outside:
    std Y+5,r1
    rjmp .Lshots_next
.Lshots_bounds_ok:
    rcall .Lshots_centers
    call ProjectileInView
    tst r24
    breq .Lshots_outside
    ldd r18,Y+4
    movw r24,r12
    adiw r24,2
    movw r20,r14
    subi r20,lo8(-2)
    sbci r21,hi8(-2)
    tst r19
    breq .Lshots_corner
    mov r22,r24
    or r22,r20
    andi r22,15
    brne .Lshots_corner
    rjmp .Lshots_advance
.Lshots_corner:
    cpi r18,5
    brlo 1f
    sbiw r24,1
1:  subi r18,3
    cpi r18,3
    brsh 2f
    subi r20,1
    sbci r21,0
2:  lsr r25
    ror r24
    lsr r25
    ror r24
    lsr r25
    ror r24
    andi r20,248
    lsl r20
    rol r21
    lsl r20
    rol r21
    lsl r20
    rol r21
    add r24,r20
    adc r25,r21
    movw r10,r24
    subi r24,lo8(-88384)
    sbci r25,hi8(-88384)
    call SpiReadByte1
    tst r24
    brne .Lshots_blocked
    clr r10
    clr r11
    rjmp .Lshots_contact
.Lshots_blocked:
    movw r24,r10
    subi r24,lo8(-11840)
    sbci r25,hi8(-11840)
    call SpiReadByte0
    ldi r18,1
    mov r10,r18
    mov r11,r24
    tst r24
    breq .Lshots_wall
    cpi r24,129
    brlo 1f
    rjmp .Lshots_advance
1:  clr r25
    subi r24,lo8(-(15808-1))
    sbci r25,hi8(-(15808-1))
    call SpiReadByte0
    cpi r24,1
    brne .Lshots_owner
    clr r10
    rjmp .Lshots_owner
.Lshots_wall:
    sbrs r8,2
    rjmp .Lshots_outside
    rcall .Lshots_store
    rcall .Lshots_centers
    andi r24,248
    andi r22,248
    mov r20,r24
    mov r18,r22
    rcall .Lshots_bounce
    rjmp .Lshots_next
.Lshots_contact:
    rcall .Lshots_centers
    clr r20
    call ContactAt
    mov r11,r24
    tst r24
    brne .Lshots_owner
    rjmp .Lshots_advance
.Lshots_owner:
    lds r18,interaction_work
    or r18,r16
    brne .Lshots_next
    tst r10
    breq 1f
    lds r18,exit_next
    tst r18
    brne .Lshots_next
1:  mov r24,r11
    mov r22,r9
    mov r20,r8
    mov r18,r17
    call ProjectileImpact
    tst r24
    breq .Lshots_advance
    cpi r24,1
    brne 2f
    std Y+5,r1
    rjmp .Lshots_hit
2:  mov r18,r24
    rcall .Lshots_store
    cpi r18,3
    brne .Lshots_hit
    mov r24,r11
    dec r24
    ldi r25,5
    call NesReadSlow
    mov r10,r24
    mov r24,r11
    dec r24
    call ObjectX
    mov r20,r24
    mov r18,r10
    rcall .Lshots_bounce
.Lshots_hit:
#if GAUNTLET_DIAGNOSTICS
    lds r24,shot_hits
    lds r25,shot_hits+1
    adiw r24,1
    sts shot_hits+1,r25
    sts shot_hits,r24
#endif
    ldi r16,1
    rjmp .Lshots_next
.Lshots_advance:
    rcall .Lshots_store
.Lshots_next:
    adiw r28,6
    inc r17
    sbrs r17,2
    rjmp .Lshots_loop
.Lshots_done:
    mov r24,r16
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    ldi r30,12
    jmp __epilogue_restores__+12
.Lshots_delta:
    add r30,r18
    adc r31,r1
    lpm r24,Z
    lsl r24
    sbc r25,r25
    ret
.Lshots_store:
    st Y,r12
    std Y+1,r13
    std Y+2,r14
    std Y+3,r15
    ret
.Lshots_centers:
    movw r24,r12
    adiw r24,2
    lsr r25
    ror r24
    movw r22,r14
    subi r22,lo8(-2)
    sbci r23,hi8(-2)
    lsr r23
    ror r22
    ret
.Lshots_bounce:
    movw r24,r28
    mov r22,r17
    jmp Ricochet
.size ShotsTick,.-ShotsTick
#endif
