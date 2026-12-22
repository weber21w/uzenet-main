/* Key lookup: semantic sprite r25:r24 -> key r24, 255 for ignored images.
 * Local clobbers only r18,r19,r24,Z,flags; preserve X and r22:r23 for the
 * zero-stack replay gate below. Bird riders/feet share their bird's key.
 */
.section .text.JoustObjectKey,"ax",@progbits
.global JoustObjectKey
.type JoustObjectKey,@function
JoustObjectKey:
    movw r30,r24
    ld r18,Z
    ldd r19,Z+1
    ldi r24,255
    cpi r18,11
    brsh .Lkey_done
    cpi r18,9
    breq .Lkey_done
    cpi r18,4
    brne 1f
    ldi r24,45
    ret
1:
    cpi r18,1
    brne .Lkey_lookup
    cpi r19,10
    brlo .Lkey_done
.Lkey_lookup:
    ldi r30,lo8(.Lkey_bases)
    ldi r31,hi8(.Lkey_bases)
    add r30,r18
    adc r31,r1
    lpm r24,Z
    add r24,r19
.Lkey_done:
    ret
.size JoustObjectKey,.-JoustObjectKey

/* Visitor ABI context r25:r24, sprite r23:r22. No saved registers or frame;
 * restore the original arguments and tail-call the compound sprite builder. */
.section .text.JoustDrawPlannedSprite,"ax",@progbits
.global JoustDrawPlannedSprite
.type JoustDrawPlannedSprite,@function
JoustDrawPlannedSprite:
    movw r26,r24
    movw r24,r22
    call JoustObjectKey
    cpi r24,63
    brsh .Ldraw_skip
    /* Use the same flash masks as admission; keep the key for the byte index. */
    mov r30,r24
    andi r30,7
    clr r31
    subi r30,lo8(-(JoustCellBits))
    sbci r31,hi8(-(JoustCellBits))
    lpm r19,Z
    lsr r24
    lsr r24
    lsr r24
    ldi r30,lo8(joust_native_object_plan)
    ldi r31,hi8(joust_native_object_plan)
    add r30,r24
    adc r31,r1
    ld r20,Z
    and r20,r19
    breq .Ldraw_skip
    movw r24,r26
    jmp JoustPutSprite
.Ldraw_skip:
    ret
.size JoustDrawPlannedSprite,.-JoustDrawPlannedSprite
.section .progmem.data.JoustObjectKeyBases,"a",@progbits
.Lkey_bases:
    .byte 0,12,0,0,45,37,39,46,61,255,58
