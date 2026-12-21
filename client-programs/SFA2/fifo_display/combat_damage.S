/* GPL-3.0-or-later. Exact recovered damage paths, normal AVR calling ABI.
 * No new state: record lookup scratch176 is consumed before every nested call.
 * Preserve byte overflow, signed special variance, guard rounding and the
 * distinction between resident fighter tables and the SPI special banks. */
#include <avr/io.h>
#include "loader_runtime.inc"
#include "loader_macros.inc"
.macro FUNC name
.section .text.\name,"ax",@progbits
.global \name
.type \name,@function
\name:
.endm
FUNC ScaleImpactDamage
    ldi r23,0
    ldi r18,32
    sub r18,r22
    sbc r23,r1
    mul r24,r18
    movw r18,r0
    mul r24,r23
    add r19,r0
    clr r1
    subi r18,lo8(-16)
    sbci r19,hi8(-16)
    mov r24,r18
    swap r24
    lsr r24
    andi r24,7
    lsl r19
    lsl r19
    lsl r19
    or r24,r19
    brne 1f
    inc r24
1:  ret
FUNC NormalDamageFrom
    push r12
    push r13
    push r15
    push r17
    push r28
    push r29
    movw r28,r24
    mov r12,r18
    mov r13,r20
    ldd r24,Y+1
    cpi r22,48
    brsh 1f
    ldd r24,Y+2
1:  clr r25
    call CombatShared8
    mov r18,r16
    andi r18,31
    add r24,r18
    adc r25,r1
    subi r24,lo8(-(L_FT_impact_variance))
    sbci r25,hi8(-(L_FT_impact_variance))
    call ImpactByte
    ld r17,Y
    add r17,r24
    mov r24,r12
    cpi r24,32
    brlo 1f
    ldi r24,31
1:  clr r25
    subi r24,lo8(-(L_FT_impact_combo_defense))
    sbci r25,hi8(-(L_FT_impact_combo_defense))
    call ImpactByte
    mov r15,r24
    mov r24,r13
    cpi r24,48
    brsh .Lnormal_defense
    call CombatShared27
    add r15,r24
.Lnormal_defense:
    mov r22,r15
    cpi r22,33
    brlo 1f
    ldi r22,32
1:  mov r24,r17
    pop r29
    pop r28
    pop r17
    pop r15
    pop r13
    pop r12
    jmp ScaleImpactDamage
FUNC SpecialTableByte
    ldi r20,lo8(walk_cache+176)
    ldi r21,hi8(walk_cache+176)
    ldi r18,1
    clr r19
    call AudioRead
    lds r24,walk_cache+176
    ret
FUNC SpecialDamageFrom
    push r10
    push r11
    push r13
    push r15
    push r17
    push r28
    push r29
    movw r28,r24
    mov r13,r12
    mov r15,r20
    mov r17,r18
    ldd r24,Y+1
    cpi r22,48
    brsh 1f
    ldd r24,Y+2
1:  clr r25
    call CombatShared8
    mov r18,r16
    andi r18,31
    add r24,r18
    adc r25,r1
    movw r22,r24
    clr r24
    clr r25
    ADDI32 r22,r23,r24,r25,L_SPECIAL_TABLE_special_variance
    call SpecialTableByte
    clr r11
    ld r10,Y
    clr r18
    sbrc r24,7
    com r18
    add r10,r24
    adc r11,r18
    sbrs r11,7
    rjmp .Lspecial_guard
    clr r10
    clr r11
.Lspecial_guard:
    tst r13
    breq .Lspecial_combo
    ldd r24,Y+10
    tst r24
    breq .Lspecial_no_damage
    ldi r24,7
    add r10,r24
    adc r11,r1
    lsr r11
    ror r10
    lsr r11
    ror r10
    lsr r11
    ror r10
.Lspecial_combo:
    mov r24,r17
    cpi r24,31
    brlo .Lspecial_combo_read
    ldi r17,31
    rjmp .Lspecial_health
.Lspecial_combo_read:
    ldd r24,Y+9
    clr r25
    call CombatShared8
    add r24,r17
    adc r25,r1
    movw r22,r24
    clr r24
    clr r25
    ADDI32 r22,r23,r24,r25,L_SPECIAL_TABLE_special_combo_defense
    call SpecialTableByte
    mov r17,r24
.Lspecial_health:
    mov r24,r15
    cpi r24,48
    brsh .Lspecial_defense
    call CombatShared27
    add r17,r24
.Lspecial_defense:
    mov r22,r17
    cpi r22,33
    brlo 1f
    ldi r22,32
1:  mov r24,r10
    call ScaleImpactDamage
    rjmp .Lspecial_damage_return
.Lspecial_no_damage:
    clr r24
.Lspecial_damage_return:
    pop r29
    pop r28
    pop r17
    pop r15
    pop r13
    pop r11
    pop r10
    ret
