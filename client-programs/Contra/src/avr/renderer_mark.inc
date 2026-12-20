/* Three exact intervals per row, relative to the viewport: 0..20,21..41,
 * 42..63. Empty left=255. No pixel padding and no callee-saved registers.
 * x=r24,y=r22,w=r20,h=r18. GPL-3.0-or-later. */
.section .text.mark,"ax",@progbits
.type mark,@function
mark:
    lds r25,dirty_top
    cp r22,r25
    brsh .Lspan_top
    sts dirty_top,r22
.Lspan_top:
    add r18,r22
    cpi r18,113
    brlo .Lspan_bottom
    ldi r18,112
.Lspan_bottom:
    lds r25,dirty_bottom
    cp r25,r18
    brsh .Lspan_height
    sts dirty_bottom,r18
.Lspan_height:
    sub r18,r22
    breq .Lspan_done
    lds r19,draw_view_byte
    sub r24,r19
    add r20,r24
    dec r20
    mov r19,r20
    cpi r24,42
    brsh .Lspan_third
    cpi r24,21
    brsh .Lspan_second
    clr r23
    cpi r20,21
    brlo .Lspan_rows
    ldi r20,20
    rcall .Lspan_rows
    ldi r24,21
    mov r20,r19
.Lspan_second:
    ldi r23,2
    cpi r20,42
    brlo .Lspan_rows
    ldi r20,41
    rcall .Lspan_rows
    ldi r24,42
    mov r20,r19
.Lspan_third:
    ldi r23,4
.Lspan_rows:
    ldi r25,6
    mul r22,r25
    movw r26,r0
    clr r1
    add r26,r23
    adc r27,r1
    subi r26,lo8(-(dirty_left))
    sbci r27,hi8(-(dirty_left))
    mov r21,r18
.Lspan_row:
    ld r25,X
    cpi r25,255
    breq .Lspan_first
    cp r24,r25
    brsh .Lspan_keep_left
    st X,r24
.Lspan_keep_left:
    adiw r26,1
    ld r25,X
    cp r25,r20
    brsh .Lspan_keep_right
    st X,r20
.Lspan_keep_right:
    adiw r26,5
    rjmp .Lspan_row_next
.Lspan_first:
    st X+,r24
    st X,r20
    adiw r26,5
.Lspan_row_next:
    dec r21
    brne .Lspan_row
.Lspan_done:
    ret
.size mark,.-mark
