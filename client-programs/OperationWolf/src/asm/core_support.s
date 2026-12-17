/* Register-resident source kernel support. AF=r16:r17, BC=r19:r18,
 * DE=r21:r20, HL=r23:r22, IX=Y and IY=X (native RAM pointers).
 * All helpers preserve these registers unless their source routine changes
 * them. r0,r2..r15,r24:r25,Z are scratch; r1 stays zero. */
#include <avr/io.h>
.section .text.wolf_core_support,"ax",@progbits
.global wolf_rb,wolf_rw,wolf_wb,wolf_ww,wolf_rom_pointer
wolf_rb:
    cpi r31,0xc0
    brlo .Lrb_rom
    cpi r31,0xc5
    brlo .Lrb_ram
    brne .Lrb_bad
    cpi r30,0x80
    brsh .Lrb_bad
.Lrb_ram:
    subi r30,lo8(-(wolf_game-0xc000))
    sbci r31,hi8(-(wolf_game-0xc000))
    ld r24,Z
    ret
.Lrb_rom:
    rcall wolf_rom_pointer
    lpm r24,Z
    ret
.Lrb_bad:
    sts wolf_game+0x582,r30
    sts wolf_game+0x583,r31
    ldi r24,1
    sts wolf_game+0x584,r24
    clr r24
    ret
wolf_rw:
    push r30
    push r31
    rcall wolf_rb
    pop r31
    pop r30
    adiw r30,1
    push r24
    rcall wolf_rb
    mov r25,r24
    pop r24
    ret
wolf_wb:
    cpi r31,0xc0
    brlo .Lwb_bad
    cpi r31,0xc5
    brlo .Lwb_ram
    brne .Lwb_mapper
    cpi r30,0x80
    brsh .Lwb_mapper
.Lwb_ram:
    subi r30,lo8(-(wolf_game-0xc000))
    sbci r31,hi8(-(wolf_game-0xc000))
    st Z,r24
    ret
.Lwb_mapper:
    cpi r31,255
    brne .Lwb_bad
    cpi r30,252
    brsh .Lwb_done
.Lwb_bad:
    sts wolf_game+0x582,r30
    sts wolf_game+0x583,r31
    push r24
    ldi r24,3
    sts wolf_game+0x584,r24
    pop r24
.Lwb_done:
    ret
wolf_ww:
    push r30
    push r31
    rcall wolf_wb
    pop r31
    pop r30
    adiw r30,1
    push r24
    mov r24,r25
    rcall wolf_wb
    pop r24
    ret
wolf_rom_pointer:
    cpi r31,0x80
    brlo .Lrom_effect
    cpi r31,0xa4
    brsh .Lrom_bad
    subi r30,lo8(-(wolf_stage_tables-0x8000))
    sbci r31,hi8(-(wolf_stage_tables-0x8000))
    ret
.Lrom_effect:
    cpi r31,0x52
    brlo .Lrom_page
    cpi r31,0x5a
    brsh .Lrom_bad
    subi r30,lo8(-(wolf_effect_tables-0x5200))
    sbci r31,hi8(-(wolf_effect_tables-0x5200))
    ret
.Lrom_page:
    .irp page,0b,0e,14,18,1c,20,23,25,2b
    cpi r31,0x\page
    brne .Lnot_\page
    subi r30,lo8(-(wolf_rom_\page\()00-0x\page\()00))
    sbci r31,hi8(-(wolf_rom_\page\()00-0x\page\()00))
    ret
.Lnot_\page:
    .endr
.Lrom_bad:
    sts wolf_game+0x582,r30
    sts wolf_game+0x583,r31
    ldi r24,1
    sts wolf_game+0x584,r24
    ldi r30,lo8(.Lrom_zero)
    ldi r31,hi8(.Lrom_zero)
    ret
.section .progmem.wolf_zero,"a",@progbits
.Lrom_zero: .byte 0,0

.section .text.wolf_emit,"ax",@progbits
.global wolf_emit,wolf_clear,wolf_damage,wolf_heal
wolf_emit:
    push r28
    push r29
    andi r16,63
    mov r4,r16
    movw r30,r22
    mov r24,r18
    clr r25
    lsl r24
    rol r25
    add r30,r24
    adc r31,r25
    call wolf_rw
    movw r22,r24
    /* Keep source count and native SAT destinations. */
    ldi r26,lo8(wolf_game+0x200)
    ldi r27,hi8(wolf_game+0x200)
    add r26,r4
    adc r27,r1
    ldi r28,lo8(wolf_game+0x280)
    ldi r29,hi8(wolf_game+0x280)
    mov r24,r4
    lsl r24
    add r28,r24
    adc r29,r1
    clr r2
    lds r24,secondary_sprites
    tst r24
    breq .Lemit_primary
    cpi r16,52
    brsh .Lemit_skip
.Lemit_primary:
    lds r24,interval_render
    tst r24
    brne .Lemit_start
    cpi r16,10
    brlo .Lemit_start
    cpi r16,52
    brsh .Lemit_start
.Lemit_skip:
    inc r2
.Lemit_start:
    /* Data regions used by sprite records are contiguous in flash. */
    movw r30,r22
    call wolf_rom_pointer
.Lemit_loop:
    lpm r24,Z+
    add r24,r21
    mov r5,r24
    cpi r24,144
    brlo .Lemit_y_valid
    cpi r24,240
    brsh .Lemit_y_valid
    ldi r24,192
    mov r5,r24
.Lemit_y_valid:
    lpm r25,Z+
    mov r24,r20
    add r24,r25
    mov r6,r24
    clr r8
    adc r8,r1
    sbrc r25,7
    dec r8
    lds r24,wolf_game+0x12e
    add r8,r24
    tst r8
    breq .Lemit_x_valid
    ldi r24,192
    mov r5,r24
.Lemit_x_valid:
    lpm r16,Z+
    tst r2
    brne .Lemit_no_store
    st X,r5
    st Y+,r6
    st Y+,r16
.Lemit_no_store:
    adiw r26,1
    subi r22,lo8(-3)
    sbci r23,hi8(-3)
    dec r19
    breq .Lemit_finish
    rjmp .Lemit_loop
.Lemit_finish:
    ldi r17,16
    tst r8
    brne .Lemit_nonzero
    ori r17,64
.Lemit_nonzero:
    sbrc r8,7
    ori r17,128
    pop r29
    pop r28
    ret
wolf_clear:
    push r26
    push r27
    ldi r30,lo8(wolf_game+0x200)
    ldi r31,hi8(wolf_game+0x200)
    add r30,r18
    adc r31,r1
    ldi r26,lo8(wolf_game+0x280)
    ldi r27,hi8(wolf_game+0x280)
    mov r24,r18
    lsl r24
    add r26,r24
    adc r27,r1
    lds r24,secondary_sprites
    tst r24
    breq .Lclear_store
    cpi r18,52
    brlo .Lclear_store
.Lclear_skip:
    adiw r26,2
    dec r19
    brne .Lclear_skip
    rjmp .Lclear_end
.Lclear_store:
    ldi r16,192
    /* Preserve the source's two-pass store order even when B=0 means
     * 256 entries and the Y and X/pattern ranges overlap. */
    mov r24,r19
.Lclear_y:
    st Z+,r16
    dec r19
    brne .Lclear_y
    mov r19,r24
.Lclear_loop:
    st X+,r1
    st X+,r1
    dec r19
    brne .Lclear_loop
.Lclear_end:
    movw r22,r26
    subi r22,lo8(wolf_game-0xc000)
    sbci r23,hi8(wolf_game-0xc000)
    ldi r20,0x80
    ldi r21,0xc2
    clr r16
    ldi r17,64
    pop r27
    pop r26
    ret
/* Damage kind in r24; source A and all virtual registers are preserved. */
wolf_damage:
    mov r2,r24
    lds r25,wolf_game+0x596
    tst r25
    brne .Ldamage_coop
    sts wolf_game+0x105,r16
    ret
.Ldamage_coop:
    cpi r24,1
    breq .Ldamage_done
    mov r25,r16
    lds r0,wolf_game+0x105
    sub r25,r0
    lds r24,wolf_game+0x595
    /* Kind two is the shooter's own penalty. */
    rjmp .Ldamage_select
.Ldamage_done:
    ret
.Ldamage_select:
    mov r24,r2
    cpi r24,2
    lds r24,wolf_game+0x595
    breq .Ldamage_apply
    lds r24,wolf_game+0x594
    andi r24,1
    ldi r30,lo8(wolf_game+0x592)
    ldi r31,hi8(wolf_game+0x592)
    add r30,r24
    adc r31,r1
    ld r0,Z
    mov r3,r0
    ldi r30,27
    cp r3,r30
    brlo .Ldamage_turn
    ldi r30,1
    eor r24,r30
.Ldamage_turn:
    mov r0,r24
    ldi r30,1
    eor r0,r30
    sts wolf_game+0x594,r0
.Ldamage_apply:
    ldi r30,lo8(wolf_game+0x592)
    ldi r31,hi8(wolf_game+0x592)
    add r30,r24
    adc r31,r1
    ld r24,Z
    add r24,r25
    cpi r24,28
    brlo .Ldamage_store
    ldi r24,27
.Ldamage_store:
    st Z,r24
    rjmp .Ldamage_minimum
wolf_heal:
    lds r24,wolf_game+0x596
    tst r24
    breq .Lheal_solo
    lds r24,wolf_game+0x595
    ldi r30,lo8(wolf_game+0x592)
    ldi r31,hi8(wolf_game+0x592)
    add r30,r24
    adc r31,r1
    rjmp .Lheal_at
.Lheal_solo:
    ldi r30,lo8(wolf_game+0x105)
    ldi r31,hi8(wolf_game+0x105)
.Lheal_at:
    ld r24,Z
    subi r24,5
    brsh .Lheal_store
    clr r24
.Lheal_store:
    st Z,r24
    lds r24,wolf_game+0x596
    tst r24
    breq .Lheal_end
    rcall .Ldamage_minimum
.Lheal_end:
    ldi r16,1
    sts wolf_game+0x106,r16
    ret
.Ldamage_minimum:
    lds r24,wolf_game+0x592
    lds r25,wolf_game+0x593
    cp r24,r25
    brlo .Lminimum_store
    mov r24,r25
.Lminimum_store:
    sts wolf_game+0x105,r24
    ret
