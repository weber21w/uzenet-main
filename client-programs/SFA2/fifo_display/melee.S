/* GPL-3.0-or-later. Two-phase melee resolution.
 * Cache both impacts, damage draws and facing before applying either strike,
 * retaining trades and the exact independent RNG advancement/read order.
 * Existing47-byte MeleeScratch at walk_cache0 is the only temporary storage. */
#include <avr/io.h>
.macro SLOT_Z base,slot
    ldi r30,lo8(\base)
    ldi r31,hi8(\base)
    add r30,\slot
    adc r31,r1
.endm
.section .text.ResolveMelee,"ax",@progbits
.global ResolveMelee
.type ResolveMelee,@function
ResolveMelee:
    push r2
    push r3
    push r8
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    movw r2,r24
    ldi r30,lo8(walk_cache)
    ldi r31,hi8(walk_cache)
    ldi r24,47
1:  st Z+,r1
    dec r24
    brne 1b
    mov r24,r22
    andi r24,1
    sts walk_cache+31,r24
    andi r22,2
    sts walk_cache+32,r22
    clr r16
.Lmelee_capture:
    ldi r17,1
    eor r17,r16
    mov r24,r16
    call GameActor
    movw r28,r26
    ldd r24,Y+4
    SLOT_Z walk_cache+39,r16
    st Z,r24
    ldd r18,Y+2
    clr r24
    cpi r18,12
    brne 1f
    inc r24
    rjmp 2f
1:  cpi r18,4
    brne 2f
    ldi r24,2
2:  SLOT_Z walk_cache+33,r16
    st Z,r24
    SLOT_Z walk_cache+31,r16
    ld r24,Z
    tst r24
    brne .Lhit_far_64
    jmp .Lmelee_capture_next
.Lhit_far_64:
    movw r24,r28
    call IsNormal
    tst r24
    brne .Lmelee_normal_yes
    movw r24,r28
    call AirAttack
    tst r24
    breq .Lmelee_special_test
.Lmelee_normal_yes:
    call CombatZ16_walk_cache_35
    ldi r24,1
    st Z,r24
.Lmelee_special_test:
    ldd r18,Y+2
    cpi r18,9
    breq .Lmelee_special_yes
    cpi r18,17
    breq .Lmelee_special_yes
    cpi r18,18
    breq .Lmelee_special_yes
    cpi r18,19
    breq .Lmelee_special_yes
    call CombatZ16_walk_cache_35
    ld r24,Z
    tst r24
    brne .Lhit_far_90
    jmp .Lmelee_capture_next
.Lhit_far_90:
    mov r24,r16
    call FighterIdentity
    tst r24
    breq 1f
    ldi r24,1
1:  mov r14,r24
    mov r24,r16
    call NormalId
    mov r22,r24
    mov r24,r14
    ldd r20,Y+3
    ldd r18,Y+2
    cpi r18,4
    brne 1f
    ldd r20,Y+7
1:  ldi r18,9
    mul r16,r18
    movw r18,r0
    clr r1
    subi r18,lo8(-(walk_cache))
    sbci r19,hi8(-(walk_cache))
    call NormalImpactLoad
    rjmp .Lmelee_random
.Lmelee_special_yes:
    call CombatZ16_walk_cache_41
    ldi r24,1
    st Z,r24
    call MeleeSpecialLoad
    ldi r18,9
    mul r16,r18
    movw r26,r0
    clr r1
    subi r26,lo8(-(walk_cache))
    sbci r27,hi8(-(walk_cache))
    ldi r30,lo8(walk_cache+18)
    ldi r31,hi8(walk_cache+18)
    ldi r24,9
1:  ld r18,Z+
    st X+,r18
    dec r24
    brne 1b
    lds r24,walk_cache+30
    SLOT_Z walk_cache+45,r16
    st Z,r24
.Lmelee_random:
    lds r24,game+58
    ldi r18,109
    call CombatShared5
    mov r10,r24
    lsr r10
    lsr r10
    lsr r10
    call CombatShared5
    mov r11,r24
    lsr r11
    lsr r11
    lsr r11
    call CombatZ16_walk_cache_41
    ld r24,Z
    tst r24
    breq .Lmelee_normal_damage
    ldi r24,lo8(walk_cache+18)
    ldi r25,hi8(walk_cache+18)
    push r16
    call MeleeDamageArgs
    clr r12
    call SpecialDamageFrom
    pop r16
    SLOT_Z walk_cache+37,r16
    st Z,r24
    ldi r24,lo8(walk_cache+18)
    ldi r25,hi8(walk_cache+18)
    push r16
    call MeleeDamageArgs
    clr r12
    inc r12
    call SpecialDamageFrom
    pop r16
    SLOT_Z walk_cache+43,r16
    st Z,r24
    rjmp .Lmelee_capture_next
.Lmelee_normal_damage:
    call MeleeImpactPointer
    push r16
    call MeleeDamageArgs
    call NormalDamageFrom
    pop r16
    SLOT_Z walk_cache+37,r16
    st Z,r24
.Lmelee_capture_next:
    call CombatZ16_walk_cache_41
    ld r24,Z
    call CustomFlags16
    sbrc r18,0
    ori r24,128
    lds r18,walk_cache+57
    sbrc r16,0
    lsr r18
    sbrc r18,0
    ori r24,64
    st Z,r24
    inc r16
    cpi r16,2
    brsh .Lmelee_apply_begin
    jmp .Lmelee_capture
.Lmelee_apply_begin:
    clr r16
.Lmelee_apply:
    ldi r17,1
    eor r17,r16
    SLOT_Z walk_cache+31,r16
    ld r24,Z
    tst r24
    brne .Lhit_far_201
    jmp .Lmelee_apply_next
.Lhit_far_201:
    mov r24,r16
    call GameActor
    movw r28,r26
    call CombatZ16_walk_cache_35
    ld r18,Z
    call CombatZ16_walk_cache_41
    ld r19,Z
    or r18,r19
    ldi r18,1
    breq .Lmelee_contact
    call MeleeImpactPointer
    movw r30,r24
    ldd r18,Z+6
    ori r18,128
.Lmelee_contact:
    std Y+8,r18
    mov r24,r16
    call FighterIdentity
    cpi r24,2
    brlo .Lmelee_legacy_level
    call CombatShared9
    ld r24,Z
    andi r24,15
    rjmp .Lmelee_strike
.Lmelee_legacy_level:
    clr r24
    call CombatZ16_walk_cache_41
    ld r18,Z
    sbrc r18,0
    rjmp .Lmelee_strike
    SLOT_Z walk_cache+33,r16
    ld r24,Z
.Lmelee_strike:
    push r16
    push r24
    call MeleeImpactPointer
    movw r12,r24
    SLOT_Z walk_cache+39,r16
    ld r22,Z
    SLOT_Z walk_cache+37,r16
    ld r20,Z
    SLOT_Z walk_cache+43,r16
    ld r18,Z
    call CombatZ16_walk_cache_41
    ld r10,Z
    SLOT_Z walk_cache+45,r16
    ld r8,Z
    call CombatShared29
    pop r16
    mov r24,r17
    call Strike
    pop r16
.Lmelee_apply_next:
    inc r16
    cpi r16,2
    brsh .Lmelee_return
    jmp .Lmelee_apply
.Lmelee_return:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r8
    pop r3
    pop r2
    ret
/* Pointer24 is preserved while argument registers are populated. */
.type MeleeDamageArgs,@function
MeleeDamageArgs:
    ldd r22,Y+5
    ldi r26,10
    mul r17,r26
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+5))
    sbci r31,hi8(-(game+5))
    ld r20,Z
    SLOT_Z game+56,r17
    ld r18,Z
    mov r16,r10
    mov r14,r11
    ret
.type MeleeImpactPointer,@function
MeleeImpactPointer:
    ldi r26,9
    mul r16,r26
    movw r24,r0
    clr r1
    subi r24,lo8(-(walk_cache))
    sbci r25,hi8(-(walk_cache))
    ret
.type MeleeSpecialLoad,@function
MeleeSpecialLoad:
    ldd r18,Y+2
    cpi r18,19
    brne .Lmelee_special_record
    ldi r18,31
    mul r16,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(super_combat+17))
    sbci r31,hi8(-(super_combat+17))
    ldi r26,lo8(walk_cache+18)
    ldi r27,hi8(walk_cache+18)
    ldi r24,13
1:  ld r18,Z+
    st X+,r18
    dec r24
    brne 1b
    ret
.Lmelee_special_record:
    mov r24,r16
    call FighterIdentity
    tst r24
    breq 1f
    ldi r24,1
1:  mov r14,r24
    ldd r18,Y+2
    cpi r18,18
    brne .Lmelee_special_motion
    call CombatZ16_game_61
    ld r22,Z
    ldd r20,Y+3
    ldi r18,9
    mul r16,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+91))
    sbci r31,hi8(-(game+91))
    ld r18,Z
    mov r24,r14
    call AirFrameAt
    mov r24,r21
    ldi r22,lo8(walk_cache+18)
    ldi r23,hi8(walk_cache+18)
    jmp SpecialImpactLoad
.Lmelee_special_motion:
    mov r24,r16
    call ProfileId
    mov r22,r24
    mov r24,r14
    ldd r20,Y+3
    ldi r18,lo8(walk_cache+18)
    ldi r19,hi8(walk_cache+18)
    jmp SpecialImpactAtLoad
