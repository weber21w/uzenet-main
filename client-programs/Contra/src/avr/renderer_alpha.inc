/* Alpha-aware restoration: only mark byte ranges containing sprite pixels.
 * x=r24,y=r22,w=r20,h=r18,id=r23,original viewport=r25.
 * Caller r2..r23 and Y preserved. GPL-3.0-or-later. */
.section .text.renderer_mark_alpha,"ax",@progbits
.type renderer_mark_alpha,@function
renderer_mark_alpha:
    push r8
    push r9
    push r10
    push r11
    push r12
    push r14
    push r15
    push r28
    push r29
    mov r11,r22
    mov r12,r18
    lds r26,draw_view_byte
    ldi r30,lo8(sprite_width)
    ldi r31,hi8(sprite_width)
    add r30,r23
    adc r31,r1
    lpm r21,Z
    clr r8
    cp r24,r25
    brne .Lalpha_source_crop
    cp r20,r21
    brsh .Lalpha_source_crop
    mov r8,r21
    sub r8,r20
.Lalpha_source_crop:
    cp r24,r26
    brsh .Lalpha_visible_left
    mov r19,r26
    sub r19,r24
    cp r19,r20
    brlo .Lalpha_trim_left
    rjmp .Lalpha_return
.Lalpha_trim_left:
    sub r20,r19
    add r8,r19
    mov r24,r26
.Lalpha_visible_left:
    mov r19,r24
    sub r19,r26
    cpi r19,64
    brlo .Lalpha_visible_width
    rjmp .Lalpha_return
.Lalpha_visible_width:
    ldi r18,64
    sub r18,r19
    cp r20,r18
    brlo .Lalpha_clipped_width
    mov r20,r18
.Lalpha_clipped_width:
    mov r9,r8
    add r9,r20
    mov r10,r24
    sub r10,r8
    sub r10,r26
    lds r18,dirty_top
    cp r11,r18
    brsh .Lalpha_top
    sts dirty_top,r11
.Lalpha_top:
    mov r18,r11
    add r18,r12
    cpi r18,113
    brlo .Lalpha_bottom
    ldi r18,112
.Lalpha_bottom:
    lds r19,dirty_bottom
    cp r19,r18
    brsh .Lalpha_height
    sts dirty_bottom,r18
.Lalpha_height:
    sub r18,r11
    mov r12,r18
    tst r12
    brne .Lalpha_get_bounds
    rjmp .Lalpha_return
.Lalpha_get_bounds:
    clr r22
    tst r11
    brne .Lalpha_top_skip
    ldi r30,lo8(sprite_height)
    ldi r31,hi8(sprite_height)
    add r30,r23
    adc r31,r1
    lpm r22,Z
    sub r22,r12
.Lalpha_top_skip:
    mov r30,r23
    clr r31
    lsl r30
    rol r31
    subi r30,lo8(-(renderer_bounds_offsets))
    sbci r31,hi8(-(renderer_bounds_offsets))
    lpm r14,Z+
    lpm r15,Z
    add r14,r22
    adc r15,r1
    ldi r18,lo8(renderer_bounds_data)
    ldi r19,hi8(renderer_bounds_data)
    add r14,r18
    adc r15,r19
    ldi r18,6
    mul r11,r18
    movw r28,r0
    clr r1
    subi r28,lo8(-(dirty_left))
    sbci r29,hi8(-(dirty_left))
.Lalpha_row:
    movw r30,r14
    lpm r18,Z+
    movw r14,r30
    mov r20,r18
    andi r20,15
    breq .Lalpha_next_row
    swap r18
    andi r18,15
    cp r18,r8
    brsh .Lalpha_bound_left
    mov r18,r8
.Lalpha_bound_left:
    cp r20,r9
    brlo .Lalpha_bound_right
    mov r20,r9
.Lalpha_bound_right:
    cp r18,r20
    brsh .Lalpha_next_row
    add r18,r10
    add r20,r10
    dec r20
    mov r19,r20
    mov r24,r18
    cpi r24,42
    brsh .Lalpha_third
    cpi r24,21
    brsh .Lalpha_second
    movw r26,r28
    cpi r20,21
    brlo .Lalpha_single
    ldi r20,20
    rcall .Lalpha_pair
    ldi r24,21
    mov r20,r19
.Lalpha_second:
    movw r26,r28
    adiw r26,2
    cpi r20,42
    brlo .Lalpha_single
    ldi r20,41
    rcall .Lalpha_pair
    ldi r24,42
    mov r20,r19
.Lalpha_third:
    movw r26,r28
    adiw r26,4
.Lalpha_single:
    /* The common single-band case avoids a call for every sprite row. */
    ld r25,X
    cpi r25,255
    breq .Lalpha_inline_first
    cp r24,r25
    brsh .Lalpha_inline_left
    st X,r24
.Lalpha_inline_left:
    adiw r26,1
    ld r25,X
    cp r25,r20
    brsh .Lalpha_next_row
    st X,r20
    rjmp .Lalpha_next_row
.Lalpha_inline_first:
    st X+,r24
    st X,r20
.Lalpha_next_row:
    adiw r28,6
    inc r11
    dec r12
    breq .Lalpha_return
    rjmp .Lalpha_row
.Lalpha_return:
    pop r29
    pop r28
    pop r15
    pop r14
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    ret
.Lalpha_pair:
    ld r25,X
    cpi r25,255
    breq .Lalpha_first_pair
    cp r24,r25
    brsh .Lalpha_pair_left
    st X,r24
.Lalpha_pair_left:
    adiw r26,1
    ld r25,X
    cp r25,r20
    brsh .Lalpha_pair_done
    st X,r20
.Lalpha_pair_done:
    ret
.Lalpha_first_pair:
    st X+,r24
    st X,r20
    ret
.size renderer_mark_alpha,.-renderer_mark_alpha
