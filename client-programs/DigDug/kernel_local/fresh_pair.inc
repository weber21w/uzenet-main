
    cpi r22,225
    brlo .L_fresh_store
    movw r30,r26
    add r30,r20
    adc r31,r21
    lpm r23,Z
    cpi r22,255
    breq .L_fresh_background
    mov r30,r23
    ldi r31,hi8(PaletteExtendedToStandardTable)
    lpm r23,Z
    cpi r22,240
    brsh .L_fresh_high
    subi r22,225
    andi r23,240
    or r22,r23
    rjmp .L_fresh_encode
.L_fresh_high:
    subi r22,240
    swap r22
    andi r23,15
    or r22,r23
.L_fresh_encode:
    mov r30,r22
    ldi r31,hi8(PaletteStandardToExtendedTable)
    lpm r22,Z
    rjmp .L_fresh_store
.L_fresh_background:
    mov r22,r23
.L_fresh_store:
    st X+,r22
