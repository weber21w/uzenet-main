/* Atomic object planner: preview r25:r24, semantic sprite r23:r22.
 * Eight saved registers and a 15-byte stack delta, no permanent scratch.
 * JoustObjectKey's local ABI preserves X and the sprite argument. All later
 * calls use the ordinary AVR ABI. The delta layout matches the bitmap marker:
 * byte count, twelve low cell bytes, then a two-byte high-bit shift register.
 * Newest cell high bit is bit 15. r16/r17 are saved only after the deep visitor.
 */
#include <avr/io.h>
.section .text.JoustPlanSprite,"ax",@progbits
.global JoustPlanSprite
.type JoustPlanSprite,@function
JoustPlanSprite:
    movw r26,r24
    movw r24,r22
    call JoustObjectKey
    cpi r24,63
    brlo .Lplan_begin
    ret
.Lplan_begin:
    mov r20,r24
    movw r24,r26
    push r12
    push r13
    push r14
    push r15
    push r28
    push r29
    in r28,_SFR_IO_ADDR(SPL)
    in r29,_SFR_IO_ADDR(SPH)
    sbiw r28,15
    in r0,_SFR_IO_ADDR(SREG)
    cli
    out _SFR_IO_ADDR(SPH),r29
    out _SFR_IO_ADDR(SREG),r0
    out _SFR_IO_ADDR(SPL),r28
    mov r15,r20
    std Y+1,r1
    std Y+14,r1
    std Y+15,r1
    movw r30,r28
    adiw r30,1
    sts joust_native_admitted_birds,r30
    sts joust_native_admitted_birds+1,r31
    lds r12,planned_work
    lds r13,planned_work+1
    lds r14,joust_native_cell_count
    sts joust_native_candidate_blits,r1
    sts joust_native_candidate_end,r14
    call JoustPutSprite
    push r16
    push r17
    lds r16,joust_native_candidate_end
    cp r16,r14
    brne .Lplan_nonempty
    rjmp .Lplan_done
.Lplan_nonempty:
    cpi r16,255
    brne .Lplan_delta
    ldi r25,1
    rjmp .Lplan_reject
.Lplan_delta:
    ldd r18,Y+1
    cpi r18,255
    breq .Lplan_tiles_reject
    lds r22,joust_native_sprite_overflow
    andi r22,127
    clr r19
    add r22,r18
    adc r19,r1
    lds r18,joust_native_tile_limit
    cp r18,r22
    cpc r1,r19
    brlo .Lplan_tiles_reject
    lds r17,planned_blits
    lds r18,joust_native_candidate_blits
    add r17,r18
    mov r18,r15
    cpi r18,2
    brsh 1f
    rjmp .Lplan_accept
1:
    mov r20,r17
    lds r24,planned_work
    lds r25,planned_work+1
    call JoustCompositorLines
    /* C promotes the u8 line count before adding its 13-line reserve. */
    cpi r24,262-FRAME_LINES-13+1
    brlo .Lplan_accept
    ldi r25,3
    rjmp .Lplan_reject
.Lplan_tiles_reject:
    ldi r25,2
.Lplan_reject:
    sts planned_work,r12
    sts planned_work+1,r13
    ldi r30,lo8(joust_native_rejected-1)
    ldi r31,hi8(joust_native_rejected-1)
    add r30,r25
    adc r31,r1
    ld r18,Z
    inc r18
    st Z,r18
    ldd r24,Y+1
    cpi r24,255
    brne .Lplan_rollback_begin
    ldi r24,12
.Lplan_rollback_begin:
    movw r26,r28
    adiw r26,2
    add r26,r24
    adc r27,r1
    ldd r22,Y+14
    ldd r23,Y+15
    tst r24
    breq .Lplan_rollback_done
.Lplan_rollback:
    ld r18,-X
    clr r19
    lsl r22
    rol r23
    adc r19,r1
    mov r30,r18
    andi r30,7
    clr r31
    subi r30,lo8(-(JoustCellBits))
    sbci r31,hi8(-(JoustCellBits))
    lpm r0,Z
    com r0
    movw r30,r18
    lsr r31
    ror r30
    lsr r31
    ror r30
    lsr r31
    ror r30
    subi r30,lo8(-(joust_native_tile_scratch))
    sbci r31,hi8(-(joust_native_tile_scratch))
    ld r18,Z
    and r18,r0
    st Z,r18
    dec r24
    brne .Lplan_rollback
.Lplan_rollback_done:
    /* A later, smaller candidate can still fit. SpriteRoom owns the live stop. */
    rjmp .Lplan_done
.Lplan_accept:
    sts joust_native_cell_count,r16
    sts planned_blits,r17
    lds r18,joust_native_sprite_overflow
    mov r19,r18
    andi r18,127
    andi r19,128
    ldd r20,Y+1
    add r18,r20
    or r18,r19
    sts joust_native_sprite_overflow,r18
    mov r30,r15
    andi r30,7
    clr r31
    subi r30,lo8(-(JoustCellBits))
    sbci r31,hi8(-(JoustCellBits))
    lpm r19,Z
    mov r30,r15
    lsr r30
    lsr r30
    lsr r30
    clr r31
    subi r30,lo8(-(joust_native_object_plan))
    sbci r31,hi8(-(joust_native_object_plan))
    ld r18,Z
    or r18,r19
    st Z,r18
.Lplan_done:
    pop r17
    pop r16
    adiw r28,15
    in r0,_SFR_IO_ADDR(SREG)
    cli
    out _SFR_IO_ADDR(SPH),r29
    out _SFR_IO_ADDR(SREG),r0
    out _SFR_IO_ADDR(SPL),r28
    pop r29
    pop r28
    pop r15
    pop r14
    pop r13
    pop r12
    ret
.size JoustPlanSprite,.-JoustPlanSprite
