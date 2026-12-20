/* Match folded opaque tiles across object-list shifts. The last overlapping
 * old patch supplies the old tile image; its coverage must contain the new
 * rectangle. Old patches covered by any current folded tile need no separate
 * removal mark. Resetting the window clears the saved prefix counts.
 * r2 holds old prefix count, with bit 7 indicating the new-mark pass.
 * Preserves r2..r17 and Y. GPL-3.0-or-later. */
.section .text.renderer_compose,"ax",@progbits
.type renderer_tile_cached,@function
renderer_tile_cached:
    sbrc r2,7
    rjmp .Ltile_current_rectangle
    movw r30,r28
    rjmp .Ltile_rectangle_ready
.Ltile_current_rectangle:
    movw r30,r14
.Ltile_rectangle_ready:
    ld r18,Z
    ldd r19,Z+1
    ldd r20,Z+2
    add r20,r18
    mov r21,r18
    andi r21,248
    mov r24,r18
    lsr r24
    lsr r24
    lsr r24
    cpi r24,24
    brlo .Ltile_slot_ready
    subi r24,24
.Ltile_slot_ready:
    mov r25,r19
    swap r25
    andi r25,15
    ldi r23,24
    mul r25,r23
    add r24,r0
    clr r1
    ldi r30,lo8(background_cache)
    ldi r31,hi8(background_cache)
    add r30,r24
    adc r31,r1
    ld r22,Z
    cpi r22,OPAQUE_SPRITE_FIRST
    brlo .Ltile_not_cached
    sbrs r2,7
    rjmp .Ltile_is_cached
    mov r23,r2
    andi r23,127
    breq .Ltile_not_cached
    ldi r26,lo8(history)
    ldi r27,hi8(history)
    tst r5
    breq .Ltile_history_ready
    subi r26,-64
    sbci r27,-1
.Ltile_history_ready:
    mov r24,r23
    lsl r24
    lsl r24
    add r26,r24
    adc r27,r1
.Ltile_old_patch:
    dec r23
    sbiw r26,4
    movw r30,r26
    ld r24,Z
    mov r25,r24
    andi r25,248
    cp r25,r21
    brne .Ltile_next_old
    ldd r25,Z+1
    cp r25,r19
    brne .Ltile_next_old
    cp r18,r24
    brlo .Ltile_not_cached
    ldd r25,Z+2
    add r25,r24
    cp r25,r20
    brlo .Ltile_not_cached
    ldi r30,lo8(previous_opaque)
    ldi r31,hi8(previous_opaque)
    tst r5
    breq .Ltile_tags_ready
    adiw r30,16
.Ltile_tags_ready:
    add r30,r23
    adc r31,r1
    ld r24,Z
    cp r24,r22
    brne .Ltile_not_cached
.Ltile_is_cached:
    ldi r24,1
    ret
.Ltile_next_old:
    tst r23
    brne .Ltile_old_patch
.Ltile_not_cached:
    clr r24
    ret
.size renderer_tile_cached,.-renderer_tile_cached
