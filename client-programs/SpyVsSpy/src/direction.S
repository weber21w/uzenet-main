/* Source-addressed native helpers, with explicit state-effect contracts.
 * AVR ABI: r1=0 on entry/exit; r2-r17/r28-r29 preserved.
 * These return memory/value results, not emulated 6502 flags/registers.
 */
.section .progmem.spy_direction,"a",@progbits
spy_direction_table:
    .incbin "../data/direction-table.bin"

/* $8990..$899A: ROM[$8904 + (input & 15)].
 * uint8_t spy_direction_8990(uint8_t input): r24 -> r24.
 */
.section .text.spy_direction_8990,"ax",@progbits
.global spy_direction_8990
.type spy_direction_8990,@function
spy_direction_8990:
    andi r24,15
    ldi r30,lo8(spy_direction_table)
    ldi r31,hi8(spy_direction_table)
    add r30,r24
    adc r31,r1
    lpm r24,Z
    ret
.size spy_direction_8990,.-spy_direction_8990

/* $899B..$89B8: update coordinate bytes with original 8-bit wrap.
 * void spy_step_899b(uint8_t xy[2], uint8_t direction): ptr r25:r24,
 * direction r22; xy corresponds to source RAM[$1E+X], RAM[$1F+X].
 */
.section .text.spy_step_899b,"ax",@progbits
.global spy_step_899b
.type spy_step_899b,@function
spy_step_899b:
    movw r26,r24
    sbrc r22,0
    rjmp .Lvertical
    ld r18,X
    sbrc r22,1
    rjmp .Lhorizontal_dec
    inc r18
    rjmp .Lstore
.Lhorizontal_dec:
    dec r18
    rjmp .Lstore
.Lvertical:
    adiw r26,1
    ld r18,X
    sbrc r22,1
    rjmp .Lvertical_inc
    dec r18
    rjmp .Lstore
.Lvertical_inc:
    inc r18
.Lstore:
    st X,r18
    ret
.size spy_step_899b,.-spy_step_899b
