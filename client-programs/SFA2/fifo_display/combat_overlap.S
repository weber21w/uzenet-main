/* GPL-3.0-or-later. Recovered hit-box overlap and spark placement.
 * Original signed16 wrapping, signed widths, unsigned heights, strict edges
 * and cosmetic PRNG are retained. No combat RNG or interrupt state is changed.
 * NormalConnect owns disposable row scratch0..63 until hit resolution begins.
 * Bytes55..63 retain contact region/first-spark metadata; grabs start at64. */
#include <avr/io.h>
#include "loader_runtime.inc"
.macro FUNC name
.section .text.\name,"ax",@progbits
.global \name
.type \name,@function
\name:
.endm
.section .progmem.combat_spark,"a",@progbits
.balign 2
SparkJitter:
    .byte 0,0,4,-4,-1,-1,1,1,-2,-2,2,2,-3,-3,3,3
FUNC SparkOverlap
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    push r28
    push r29
    mov r27,r24
    movw r28,r16
    movw r30,r20
    ld r24,Z
    ldd r25,Z+1
    movw r30,r22
    ld r10,Z
    ldd r11,Z+1
    ldd r14,Z+2
    ldd r15,Z+3
    ldd r22,Z+4
    clr r26
    sbrc r24,7
    com r26
    tst r22
    breq 1f
    neg r26
    neg r24
    sbci r26,0
1:  add r10,r24
    adc r11,r26
    clr r26
    sbrc r25,7
    com r26
    sub r14,r25
    sbc r15,r26
    ld r24,Y
    ldd r25,Y+1
    movw r30,r18

    ld r12,Z
    ldd r13,Z+1
    ldd r18,Z+2
    ldd r19,Z+3
    ldd r22,Z+4
    clr r26
    sbrc r24,7
    com r26
    tst r22
    breq 1f
    neg r26
    neg r24
    sbci r26,0
1:  add r12,r24
    adc r13,r26
    clr r26
    sbrc r25,7
    com r26
    ldd r22,Y+2
    ldd r23,Y+3
    movw r28,r18
    sub r28,r25
    sbc r29,r26
    movw r24,r10
    sub r24,r12
    sbc r25,r13
    sbrs r25,7
    rjmp 1f
    neg r25
    neg r24
    sbci r25,0
1:  movw r30,r20
    ldd r18,Z+2
    clr r19
    sbrc r18,7
    com r19
    clr r26
    sbrc r22,7
    com r26
    add r18,r22
    adc r19,r26
    cp r24,r18
    cpc r25,r19
    brlt 1f
    jmp .Lspark_miss
1:  movw r20,r24
    movw r24,r14
    sub r24,r28
    sbc r25,r29
    sbrs r25,7
    rjmp 1f
    neg r25
    neg r24
    sbci r25,0
1:  ldd r18,Z+3
    clr r19
    add r18,r23
    adc r19,r1
    cp r24,r18
    cpc r25,r19
    brlt 1f
    jmp .Lspark_miss
1:  add r20,r24
    adc r21,r25
    sts walk_cache+58,r20
    sts walk_cache+59,r21
    lds r24,game+20
    ldi r18,109
    mul r24,r18
    mov r24,r0
    clr r1
    subi r24,-89
    mov r19,r24
    swap r24
    andi r24,15
    ldi r30,lo8(SparkJitter)
    ldi r31,hi8(SparkJitter)
    add r30,r24
    adc r31,r1
    lpm r18,Z
    andi r19,15
    ldi r30,lo8(SparkJitter)
    ldi r31,hi8(SparkJitter)
    add r30,r19
    adc r31,r1
    lpm r19,Z
    movw r24,r10
    add r24,r12
    adc r25,r13
    asr r25
    ror r24
    clr r20
    sbrc r18,7
    com r20
    add r24,r18
    adc r25,r20
    ldi r18,25
    call CombatShared19
    asr r23
    ror r22
    asr r23
    ror r22
    asr r23
    ror r22
    asr r23
    ror r22
    asr r23
    ror r22
    subi r22,lo8(-4)
    sbci r23,hi8(-4)
    ldi r30,lo8(spark_x)
    ldi r31,hi8(spark_x)
    mov r24,r27
    lsl r24
    add r30,r24
    adc r31,r1
    st Z,r22
    std Z+1,r23
    mov r10,r27
    movw r22,r14
    add r22,r28
    adc r23,r29
    asr r23
    ror r22
    ldi r24,20
    clr r25
    sub r24,r22
    sbc r25,r23
    clr r18
    sbrc r19,7
    com r18
    sub r24,r19
    sbc r25,r18
    ldi r18,5
    call CombatShared19
    movw r24,r22
    /* Unsigned16 /7: reciprocal9363/2^16 overestimates by at most1.
     * Correct that estimate when q*7 exceeds the original wrapped product. */
    movw r26,r24
    ldi r18,147
    ldi r19,36
    call CombatShared3
    ldi r18,7
    call CombatShared19
    cp r26,r22
    cpc r27,r23
    brsh 1f
    sbiw r24,1
1:  mov r22,r24
    subi r22,16
    ldi r30,lo8(spark_height)
    ldi r31,hi8(spark_height)
    add r30,r10
    adc r31,r1
    st Z,r22
    ldi r24,1
    rjmp .Lspark_return
.Lspark_miss:
    clr r24
.Lspark_return:
    pop r29
    pop r28
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    ret
FUNC NormalConnect
    push r12
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    mov r16,r24
    sts walk_cache+56,r1
    ldi r22,lo8(walk_cache)
    ldi r23,hi8(walk_cache)
    call FighterShape
    lds r24,walk_cache+16
    sbrs r24,3
    jmp .Lconnect_no
    ldi r24,1
    eor r24,r16
    mov r12,r24
    ldi r22,lo8(walk_cache+17)
    ldi r23,hi8(walk_cache+17)
    call FighterShape
    ldi r28,lo8(walk_cache+34)
    ldi r29,hi8(walk_cache+34)
    mov r24,r16
    call ConnectOrigin
    ldi r28,lo8(walk_cache+39)
    ldi r29,hi8(walk_cache+39)
    mov r24,r12
    call ConnectOrigin
    ldi r24,1
    mov r14,r24
    clr r15
.Lconnect_box:
    lds r24,walk_cache+33
    and r24,r14
    breq .Lconnect_next
    mov r24,r15
    lsl r24
    lsl r24
    clr r25
    subi r24,lo8(-(walk_cache+17))
    sbci r25,hi8(-(walk_cache+17))
    movw r16,r24
    mov r24,r12
    ldi r22,lo8(walk_cache+34)
    ldi r23,hi8(walk_cache+34)
    ldi r20,lo8(walk_cache+12)
    ldi r21,hi8(walk_cache+12)
    ldi r18,lo8(walk_cache+39)
    ldi r19,hi8(walk_cache+39)
    call SparkOverlap
    tst r24
    breq .Lconnect_next
    mov r24,r12
    mov r22,r15
    call ContactRegionRecord
.Lconnect_next:
    lsl r14
    inc r15
    mov r24,r15
    cpi r24,3
    brlo .Lconnect_box
    lds r24,walk_cache+56
    tst r24
    breq .Lconnect_no
    cpi r24,3
    brne .Lconnect_hit
    ldi r18,2
    sbrc r12,0
    lsr r18
    lds r19,walk_cache+57
    or r19,r18
    sts walk_cache+57,r19
.Lconnect_hit:
    ldi r24,1
    rjmp .Lconnect_return
.Lconnect_no:
    clr r24
.Lconnect_return:
    pop r29
    pop r28
    jmp CombatRestore3
/* Y=destination5-byte origin, slot24; Y is not advanced. */
.type ConnectOrigin,@function
ConnectOrigin:
    push r16
    mov r16,r24
    call GameActor
    movw r30,r26
    ldd r18,Z+4
    ldi r24,0
    tst r18
    brne 1f
    inc r24
1:  std Y+4,r24
    ld r24,Z
    ldd r25,Z+1
    call SourceX
    st Y,r24
    std Y+1,r25
    mov r24,r16
    call CollisionLift
    neg r25
    neg r24
    sbci r25,0
    std Y+2,r24
    std Y+3,r25
    pop r16
    ret
/* Contact eligibility owns a13-byte impact at44..56. It is consumed before
 * NormalConnect or later melee resolution; neither lookup uses these bytes. */
FUNC Connect
    call CustomPaused
    breq .Lcontact_update_runs
    clr r24
    ret
.Lcontact_update_runs:
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    mov r16,r24
    ldi r17,1
    eor r17,r24
    lds r18,game+26
    lds r19,game+27
    or r18,r19
    breq .Lcombat_far_358
    jmp .Lcontact_no
.Lcombat_far_358:
    call GameActor
    movw r28,r26
    ldd r18,Y+5
    tst r18
    brne .Lcombat_far_363
    jmp .Lcontact_no
.Lcombat_far_363:
    mov r24,r17
    call GameActor
    movw r30,r26
    ldd r18,Z+5
    tst r18
    brne .Lcombat_far_369
    jmp .Lcontact_no
.Lcombat_far_369:
    movw r24,r26
    call Invulnerable
    tst r24
    breq .Lcombat_far_373
    jmp .Lcontact_no
.Lcombat_far_373:
    ldd r18,Y+2
    cpi r18,19
    brne .Lcontact_normal
    ldi r18,31
    mul r16,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(super_combat))
    sbci r31,hi8(-(super_combat))
    ldd r14,Z+23
    tst r14
    brne .Lcombat_far_385
    jmp .Lcontact_empty
.Lcombat_far_385:
    ldd r15,Z+30
    lds r18,game+101
    tst r17
    breq 1f
    lds r18,game+102
1:  cp r15,r18
    brsh .Lcombat_far_392
    jmp .Lcontact_no
.Lcombat_far_392:
    ldd r15,Z+28
    lds r18,game+71
    tst r17
    breq 1f
    lds r18,game+72
1:  cp r15,r18
    brsh .Lcombat_far_399
    jmp .Lcontact_no
.Lcombat_far_399:
    rjmp .Lcontact_unique
.Lcontact_normal:
    movw r24,r28
    call IsNormal
    tst r24
    brne .Lcontact_normal_frame
    movw r24,r28
    call AirAttack
    tst r24
    breq .Lcontact_special
.Lcontact_normal_frame:
    mov r24,r16
    call FighterFrame
    mov r14,r25
    mov r24,r14
    clr r25
    subi r24,lo8(-(L_FT_normal_juggle))
    sbci r25,hi8(-(L_FT_normal_juggle))
    call ImpactByte
    lds r18,game+101
    tst r17
    breq 1f
    lds r18,game+102
1:  cp r24,r18
    brsh .Lcombat_far_424
    jmp .Lcontact_no
.Lcombat_far_424:
    mov r24,r14
    clr r25
    subi r24,lo8(-(L_FT_normal_contact_limits))
    sbci r25,hi8(-(L_FT_normal_contact_limits))
    call ImpactByte
    lds r18,game+71
    tst r17
    breq 1f
    lds r18,game+72
1:  cp r24,r18
    brsh .Lcombat_far_435
    jmp .Lcontact_no
.Lcombat_far_435:
    mov r24,r16
    call NormalId
    mov r15,r24
    ldd r20,Y+3
    ldd r18,Y+2
    cpi r18,4
    brne 1f
    ldd r20,Y+7
1:  push r20
    mov r24,r16
    call FighterIdentity
    tst r24
    breq 1f
    ldi r24,1
1:  pop r20
    mov r22,r15
    ldi r18,lo8(walk_cache+44)
    ldi r19,hi8(walk_cache+44)
    call NormalImpactLoad
    lds r14,walk_cache+50
    tst r14
    brne .Lcombat_far_457
    jmp .Lcontact_empty
.Lcombat_far_457:
    rjmp .Lcontact_unique
.Lcontact_special:
    ldd r18,Y+2
    cpi r18,9
    breq .Lcontact_motion
    cpi r18,17
    breq .Lcontact_motion
    cpi r18,18
    breq .Lcombat_far_466
    jmp .Lcontact_no
.Lcombat_far_466:
    ldi r30,lo8(game+61)
    ldi r31,hi8(game+61)
    add r30,r16
    adc r31,r1
    ld r22,Z
    ldd r20,Y+3
    ldi r18,9
    mul r16,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+91))
    sbci r31,hi8(-(game+91))
    ld r18,Z
    push r18
    push r20
    push r22
    mov r24,r16
    call FighterIdentity
    tst r24
    breq 1f
    ldi r24,1
1:  pop r22
    pop r20
    pop r18
    call AirFrameAt
    mov r24,r21
    ldi r22,lo8(walk_cache+44)
    ldi r23,hi8(walk_cache+44)
    call SpecialImpactLoad
    rjmp .Lcontact_special_loaded
.Lcontact_motion:
    mov r24,r16
    call ProfileId
    mov r15,r24
    mov r24,r16
    call FighterIdentity
    tst r24
    breq 1f
    ldi r24,1
1:  mov r22,r15
    ldd r20,Y+3
    ldi r18,lo8(walk_cache+44)
    ldi r19,hi8(walk_cache+44)
    call SpecialImpactAtLoad
.Lcontact_special_loaded:
    lds r18,game+101
    tst r17
    breq 1f
    lds r18,game+102
1:  tst r18
    brne .Lcontact_no
    lds r14,walk_cache+50
    tst r14
    breq .Lcontact_empty
    ldd r24,Y+8
    sbrs r24,7
    rjmp .Lcontact_limit
    andi r24,127
    cp r24,r14
    breq .Lcontact_no
.Lcontact_limit:
    lds r24,walk_cache+55
    lds r18,game+71
    tst r17
    breq 1f
    lds r18,game+72
1:  cp r24,r18
    brlo .Lcontact_no
    rjmp .Lcontact_apply
.Lcontact_empty:
    ldd r24,Y+8
    andi r24,128
    std Y+8,r24
    rjmp .Lcontact_no
.Lcontact_unique:
    ldd r24,Y+8
    sbrs r24,7
    rjmp .Lcontact_apply
    andi r24,127
    cp r24,r14
    breq .Lcontact_no
.Lcontact_apply:
    mov r24,r16
    call NormalConnect
    rjmp .Lcontact_return
.Lcontact_no:
    clr r24
.Lcontact_return:
    jmp CombatRestore0

/* Source C0:A60D selects body on equal head/body Manhattan distance. Keep
 * the first matching spark coordinates unchanged while checking later boxes.
 * r24=victim slot, r22=hurt-box index; scratch55..63 is foreground-only. */
FUNC ContactRegionRecord
    mov r26,r24
    ldi r30,lo8(spark_x)
    ldi r31,hi8(spark_x)
    mov r18,r24
    lsl r18
    add r30,r18
    adc r31,r1
    lds r18,walk_cache+56
    tst r18
    brne .Lregion_existing
    ldi r18,1
    tst r22
    breq 1f
    ldi r18,3
1:  sts walk_cache+56,r18
    lds r18,walk_cache+58
    lds r19,walk_cache+59
    sts walk_cache+60,r18
    sts walk_cache+61,r19
    ld r18,Z
    ldd r19,Z+1
    sts walk_cache+62,r18
    sts walk_cache+63,r19
    ldi r30,lo8(spark_height)
    ldi r31,hi8(spark_height)
    add r30,r26
    adc r31,r1
    ld r18,Z
    sts walk_cache+55,r18
    ret
.Lregion_existing:
    cpi r22,1
    brne .Lregion_restore
    lds r18,walk_cache+58
    lds r19,walk_cache+59
    lds r20,walk_cache+60
    lds r21,walk_cache+61
    cp r20,r18
    cpc r21,r19
    brlo .Lregion_restore
    ldi r18,3
    sts walk_cache+56,r18
.Lregion_restore:
    lds r18,walk_cache+62
    lds r19,walk_cache+63
    st Z,r18
    std Z+1,r19
    ldi r30,lo8(spark_height)
    ldi r31,hi8(spark_height)
    add r30,r26
    adc r31,r1
    lds r18,walk_cache+55
    st Z,r18
    ret
