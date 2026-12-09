; UNOS native GEOS 128 virtual input driver. GPL-2.0-or-later.
; Four standard input-driver entry points; private mailbox belongs to this
; driver's reserved $fd00-$fe7f region. No GEOS kernel code is redistributed.
.setcpu "6502"
.segment "CODE"
start:
    jmp init
    jmp slow
    jmp update
    rts                         ; SetMouse
    .byte "UNOS128"              ; signature at $fd0a
init:
    lda #0
    sta $3a
    sta $3b
    sta $3c
    sta ack
    sta pending
    sta previous
    sta heartbeat
    lda #$80
    sta $8505                   ; released
slow:
    rts
update:
    inc heartbeat
    lda pending
    cmp ack
    beq done
    lda xpos
    sta $3a
    lda xpos+1
    sta $3b
    lda ypos
    sta $3c
    lda $39
    ora #$40                    ; position changed
    sta $39
    lda button
    cmp previous
    beq consume
    sta previous
    lda #$80
    ldx button
    beq released
    lda #0
released:
    sta $8505
    lda $39
    ora #$20                    ; button changed
    sta $39
consume:
    lda pending
    sta ack
done:
    rts
.res $170-(*-start),0            ; fixed mailbox at $fe70
xpos:     .word 0
ypos:     .byte 0
button:   .byte 0
pending:  .byte 0
ack:      .byte 0
previous: .byte 0
heartbeat: .byte 0
.res $180-(*-start),0
