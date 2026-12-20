.export _dli, _sio
.segment "CODE"
_dli:
    pha
    lda $D40B
    cmp #60
    bcs bottom
    lda #$84
    sta $D40A
    sta $D409
    lda #$28
    sta $D017
    lda #$0E
    sta $D018
    pla
    rti
bottom:
    lda #$80
setfont:
    sta $D40A
    sta $D409
    lda #$0E
    sta $D017
    lda #0
    sta $D018
    pla
    rti
_sio:
    jsr $E459
    tya
    ldx #0
    rts
