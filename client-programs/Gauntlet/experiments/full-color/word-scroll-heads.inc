/* Eight fine-X heads share the 29 complete groups in word-stream-line.S.
 * A head costs 48+42-6*fine cycles. Its last fine pixels cost 6*fine.
 * No skipped pixel reaches PORTC; every visible output remains six apart.
 */
.Lword_heads:
    .irp fine,0,1,2,3,4,5,6,7
    .word pm(.Lword_head\fine)
    .endr
.macro fc_word_head fine
.Lword_head\fine:
    .if \fine == 0
    ldi r30,lo8(pm(fc_word_black))
    ldi r31,hi8(pm(fc_word_black))
    .else
    ldi r30,lo8(pm(.Lword_tail\fine))
    ldi r31,hi8(pm(.Lword_tail\fine))
    .endif
    .rept 42-6*\fine
    nop
    .endr
    out _SFR_IO_ADDR(SPDR),r1
    .if \fine == 0
    out _SFR_IO_ADDR(PORTC),r2
    .else
    nop
    .endif
    in r20,_SFR_IO_ADDR(SPDR)
    mov r27,r20
    swap r27
    andi r27,15
    nop
    .if \fine <= 1
    out _SFR_IO_ADDR(PORTC),r3
    .else
    nop
    .endif
    nop
    mov r21,r20
    andi r21,15
    nop /* The head does not consume a main-loop iteration. */
    nop
    .if \fine <= 2
    out _SFR_IO_ADDR(PORTC),r4
    .else
    nop
    .endif
    nop
    nop
    out _SFR_IO_ADDR(SPDR),r1
    in r26,_SFR_IO_ADDR(SPDR)
    nop
    .if \fine <= 3
    out _SFR_IO_ADDR(PORTC),r5
    .else
    nop
    .endif
    ld r2,X+
    ld r3,X+
    nop
    .if \fine <= 4
    out _SFR_IO_ADDR(PORTC),r6
    .else
    nop
    .endif
    ld r4,X+
    ld r5,X+
    mov r27,r21
    .if \fine <= 5
    out _SFR_IO_ADDR(PORTC),r7
    .else
    nop
    .endif
    out _SFR_IO_ADDR(SPDR),r1
    in r26,_SFR_IO_ADDR(SPDR)
    ld r6,X+
    nop
    .if \fine <= 6
    out _SFR_IO_ADDR(PORTC),r8
    .else
    nop
    .endif
    ld r7,X+
    ld r8,X+
    nop
    out _SFR_IO_ADDR(PORTC),r9
    ld r9,X+
    rjmp .Lword_loop
.endm
.irp fine,0,1,2,3,4,5,6,7
    fc_word_head \fine
.endr
.macro fc_word_tail fine
.Lword_tail\fine:
    .set fc_tail_pixel,0
    .irp n,2,3,4,5,6,7,8
    .if fc_tail_pixel < \fine
    out _SFR_IO_ADDR(PORTC),r\n
    .if fc_tail_pixel == \fine-1
    .rept 3
    nop
    .endr
    rjmp fc_word_black
    .else
    .rept 5
    nop
    .endr
    .endif
    .endif
    .set fc_tail_pixel,fc_tail_pixel+1
    .endr
.endm
.irp fine,1,2,3,4,5,6,7
    fc_word_tail \fine
.endr
