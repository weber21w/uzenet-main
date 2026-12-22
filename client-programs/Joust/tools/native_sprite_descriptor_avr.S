/* AVR ABI: accept a sprite ID in r24, return view base, bank, tile base
 * and frame stride in r22:r23:r24:r25. Unknown IDs return zero. */
.section .text.JoustUzebox_SpriteDescriptor,"ax",@progbits
.global JoustUzebox_SpriteDescriptor
.type JoustUzebox_SpriteDescriptor,@function
JoustUzebox_SpriteDescriptor:
    mov r30,r24
    subi r30,0x10
    cpi r30,4
    brlo .Ldescriptor_read
    subi r30,0x10
    cpi r30,4
    brlo .Ldescriptor_actor
    subi r30,0x10
    cpi r30,3
    brlo .Ldescriptor_egg
    subi r30,0x60
    cpi r30,4
    brlo .Ldescriptor_effect
    /* The five remaining IDs are multiples of 16 in 0x40..0x80. */
    mov r30,r24
    andi r30,15
    brne .Ldescriptor_invalid
    subi r24,0x40
    cpi r24,0x41
    brsh .Ldescriptor_invalid
    swap r24
    ldi r30,11
    add r30,r24
    rjmp .Ldescriptor_read
.Ldescriptor_actor:
    subi r30,-4
    rjmp .Ldescriptor_read
.Ldescriptor_egg:
    subi r30,-8
    rjmp .Ldescriptor_read
.Ldescriptor_effect:
    subi r30,-16
.Ldescriptor_read:
    lsl r30
    lsl r30
    ldi r31,hi8(JoustNativeSpriteDescriptors)
    ldi r18,lo8(JoustNativeSpriteDescriptors)
    add r30,r18
    adc r31,r1
    lpm r22,Z+
    lpm r23,Z+
    lpm r24,Z+
    lpm r25,Z
    ret
.Ldescriptor_invalid:
    clr r22
    clr r23
    movw r24,r22
    ret
.size JoustUzebox_SpriteDescriptor,.-JoustUzebox_SpriteDescriptor

.section .progmem.data.JoustNativeSpriteDescriptors,"a",@progbits
.global JoustNativeSpriteDescriptors
.type JoustNativeSpriteDescriptors,@object
JoustNativeSpriteDescriptors:
    /* 0x10..0x13: player birds and riders */
    .byte 0x20,1,0x20,4
    .byte 0x28,1,0x40,4
    .byte 0x40,2,0x20,1
    .byte 0x40,2,0x28,1
    /* 0x20..0x23: enemy birds and rider */
    .byte 0x30,1,0x60,4
    .byte 0x38,1,0x60,4
    .byte 0x40,1,0x60,4
    .byte 0x40,2,0x30,1
    /* 0x30..0x32: egg, hatching egg and egg rider */
    .byte 0x50,2,0x40,1
    .byte 0x52,2,0x44,1
    .byte 0x48,2,0x50,1
    /* 0x40, 0x50, 0x60, 0x70, 0x80 */
    .byte 0x60,3,0x20,4
    .byte 0x70,3,0x50,4
    .byte 0x80,3,0x60,1
    .byte 0x90,3,0x64,2
    .byte 0xa0,4,0x20,2
    /* 0x90..0x93: flame, spawn feet, lava sparkle, egg shell */
    .byte 0xb0,4,0x01,2
    .byte 0xc0,2,0x58,1
    .byte 0xd1,4,0x2c,1
    .byte 0xd0,2,0x42,1
.size JoustNativeSpriteDescriptors,.-JoustNativeSpriteDescriptors
