#if WITH_UZENET

/* Local-only footer state, cleared by the AVR CRT along with BSS. */
.section .joust_chat_state,"aw",@nobits
.global joust_chat
.type joust_chat,@object
joust_chat:
    .zero 26
.size joust_chat,.-joust_chat

.section .text.JoustChat_Op,"ax",@progbits
.global JoustChat_Op
.type JoustChat_Op,@function
JoustChat_Op:
    clr r24
    lds r18,joust_chat+21
    andi r18,192
    brne .Lco_done
    lds r18,joust_chat+22
    cpi r18,255
    breq .Lco_done
    lds r19,joust_chat+23
    sbrs r19,6
    ret
    cpi r18,128
    breq .Lco_next
    sbrs r19,7
    ret
    ldi r24,6
    rjmp .Lco_send
.Lco_next:
    ldi r24,7
.Lco_send:
    andi r19,191
    sts joust_chat+23,r19
.Lco_done:
    ret
.size JoustChat_Op,.-JoustChat_Op

.section .text.JoustChat_Frame,"ax",@progbits
.global JoustChat_Frame
.type JoustChat_Frame,@function
JoustChat_Frame:
    call GetVsyncCounter
    andi r24,63
    mov r18,r24
    lds r19,joust_chat+21
    lds r20,joust_chat+22
    lds r21,joust_chat+23
    sbrs r19,6
    rjmp .Lcf_active
    andi r19,31
    ori r19,128
    ldi r20,25
    ldi r24,152
    rjmp .Lcf_pad
.Lcf_active:
    sbrs r19,7
    ret
    sub r24,r21
    andi r24,63
    cpi r24,6
    brsh .Lcf_due
    ret
.Lcf_due:
    tst r20
    breq .Lcf_shift
    dec r20
    lds r24,joust_chat+25
    subi r24,6
.Lcf_pad:
    sts joust_chat+25,r24
    rjmp .Lcf_store
.Lcf_shift:
    ldi ZL,lo8(joust_chat+21)
    ldi ZH,hi8(joust_chat+21)
    ldi r22,21
    ldi r25,4
    clr r23
.Lcf_loop:
    ld r24,-Z
    mul r24,r25
    or r1,r23
    st Z,r1
    mov r23,r0
    dec r22
    brne .Lcf_loop
    clr r1
    dec r19
    mov r24,r19
    andi r24,31
    brne .Lcf_store
.Lcf_empty:
    clr r19
    ldi r20,128
.Lcf_store:
    sts joust_chat+21,r19
    sts joust_chat+22,r20
    andi r21,192
    or r21,r18
    sts joust_chat+23,r21
    lds ZL,joust_chat
    andi ZL,63
    subi ZL,lo8(-(JoustUzeboxTileBankBgRemap+32))
    ldi ZH,hi8(JoustUzeboxTileBankBgRemap+32)
    lpm r24,Z
    sts joust_chat+24,r24
.Lcf_done:
    ret
.size JoustChat_Frame,.-JoustChat_Frame

/* Normal u8 ABI; private caller additionally relies on r24/r25 being the
 * only clobbered registers of this pure glyph mapper. Checked exhaustively. */
#endif

.section .text.JoustFrontendGlyph,"ax",@progbits
.global JoustFrontendGlyph
.type JoustFrontendGlyph,@function
JoustFrontendGlyph:
    subi r24,65
    cpi r24,26
    brlo .Lcg_alpha
    subi r24,-17
    cpi r24,10
    brlo .Lcg_digit
    cpi r24,253
    breq .Lcg_dash
    cpi r24,15
    breq .Lcg_question
    cpi r24,252
    breq .Lcg_comma
    cpi r24,254
    breq .Lcg_period
    subi r24,12
    lsr r24
    brcs .Lcg_blank
    cpi r24,2
    brsh .Lcg_blank
    subi r24,-50
    ret
.Lcg_blank:
    clr r24
    ret
.Lcg_alpha:
    subi r24,-23
    ret
.Lcg_digit:
    inc r24
    ret
.Lcg_dash:
    ldi r24,49
    ret
.Lcg_question:
    ldi r24,52
    ret
.Lcg_comma:
    ldi r24,53
    ret
.Lcg_period:
    ldi r24,54
    ret
.size JoustFrontendGlyph,.-JoustFrontendGlyph

/* Reply pointer r21:r20, length r22, status r24. Glyph normalization uses the
 * private leaf above, so the decoder needs no saved registers/local frame. */
#if WITH_UZENET
.section .text.JoustChat_Receive,"ax",@progbits
.global JoustChat_Receive
.type JoustChat_Receive,@function
JoustChat_Receive:
    cpi r22,3
    brne .Lcr_status
    andi r24,127
    brne .Lcr_disable
    lds r24,joust_chat+23
    andi r24,63
    sts joust_chat+23,r24
    clr r18
    clr r24
    rjmp .Lcr_store
.Lcr_status:
    cpi r24,128
    breq .Lcr_validate
.Lcr_disable:
    clr r18
    ser r24
    rjmp .Lcr_store
.Lcr_bad:
    ldi r18,31
    ldi r24,128
    rjmp .Lcr_store
.Lcr_validate:
    movw ZL,r20
    cpi r22,9
    brlo .Lcr_bad
    cpi r22,23
    brsh .Lcr_bad
    ldd r24,Z+5
    tst r24
    brne .Lcr_bad
    lds r18,joust_chat+21
    andi r18,31
    breq .Lcr_count_ok
    cpi r18,14
    brne .Lcr_bad
.Lcr_count_ok:
    mov r19,r22
    subi r19,8
    ldd r23,Z+6
    cpi r23,129
    brsh .Lcr_bad
    ldd r20,Z+7
    cp r20,r23
    brsh .Lcr_bad
    mov r21,r20
.Lcr_offset:
    cpi r21,28
    brlo .Lcr_offset_done
    subi r21,28
    rjmp .Lcr_offset
.Lcr_offset_done:
    cp r21,r18
    brne .Lcr_bad
    sub r23,r20
    cp r23,r19
    brlo .Lcr_bad
    breq .Lcr_final
    cpi r19,14
    brne .Lcr_bad
    rjmp .Lcr_payload
.Lcr_final:
    ori r19,128
.Lcr_payload:
    movw XL,ZL
    adiw XL,8
    tst r18
    brne .Lcr_char
    ldi ZL,lo8(joust_chat)
    ldi ZH,hi8(joust_chat)
    ldi r20,21
.Lcr_clear:
    st Z+,r1
    dec r20
    brne .Lcr_clear
.Lcr_char:
    ld r24,X+
    mov r25,r24
    subi r25,97
    cpi r25,26
    brsh .Lcr_upper
    subi r24,32
.Lcr_upper:
    mov r25,r24
    call JoustFrontendGlyph
    tst r24
    brne .Lcr_glyph
    cpi r25,32
    breq .Lcr_glyph
    ldi r24,52
.Lcr_glyph:
    mov r20,r18
    ldi r21,6
    mul r20,r21
    mov r20,r0
    clr r1
    mov r21,r20
    andi r20,7
    lsr r21
    lsr r21
    lsr r21
    ldi ZL,lo8(joust_chat)
    ldi ZH,hi8(joust_chat)
    add ZL,r21
    adc ZH,r1
    clr r25
    tst r20
    breq .Lcr_shifted
.Lcr_shift:
    lsl r24
    rol r25
    dec r20
    brne .Lcr_shift
.Lcr_shifted:
    ld r22,Z
    or r22,r24
    st Z+,r22
    ld r22,Z
    or r22,r25
    st Z,r22
.Lcr_stored:
    inc r18
    dec r19
    mov r20,r19
    andi r20,15
    brne .Lcr_char
    ldi r24,128
    sbrc r19,7
    rjmp .Lcr_ready
    cpi r18,28
    brne .Lcr_store
.Lcr_ready:
    ori r18,64
    clr r24
.Lcr_store:
    sts joust_chat+21,r18
    sts joust_chat+22,r24
.Lcr_done:
    ret
.size JoustChat_Receive,.-JoustChat_Receive
#endif
