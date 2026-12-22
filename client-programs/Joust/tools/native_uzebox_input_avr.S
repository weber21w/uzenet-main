/* Native controller policy. Four-byte InputState returns in r22..r25.
 * Raw words retain RESET in bit 8; all other upper bits are ignored.
 * Leaf mapper uses only call-clobbered registers, no SRAM or stack scratch. */
.section .text.UzeboxInput_MapRawTo7800,"ax",@progbits
.global UzeboxInput_MapRawTo7800
.type UzeboxInput_MapRawTo7800,@function
UzeboxInput_MapRawTo7800:
    movw r30,r24
    or r24,r25
    breq .Lneutral
    ld r18,Z+
    ld r19,Z+
    ld r20,Z+
    ld r21,Z
    jmp JoustInput_MapWords
.Lneutral:
    ldi r22,0xff
    ldi r23,0x80
    ldi r24,0x80
    ldi r25,0xff
    ret
.size UzeboxInput_MapRawTo7800,.-UzeboxInput_MapRawTo7800

/* Independent section: shipping callers use registers directly, so the
 * pointer adapter above can be garbage-collected without the mapper core. */
.section .text.JoustInput_MapWords,"ax",@progbits
.global JoustInput_MapWords
.type JoustInput_MapWords,@function
JoustInput_MapWords:
.Lmap_words:
    mov r22,r18
    swap r22
    andi r22,0xf0
    mov r25,r20
    andi r25,0x0f
    or r22,r25
    com r22
    ldi r23,0x80
    sbrc r18,4
    clr r23
    sbrc r18,5
    clr r23
    ldi r24,0x80
    sbrc r20,4
    clr r24
    sbrc r20,5
    clr r24
    ldi r25,0xff
    or r19,r21
    sbrc r19,0
    andi r25,0xfe
    or r18,r20
    sbrc r18,7
    andi r25,0xfd
    sbrc r18,6
    andi r25,0xf7
    ret
.size JoustInput_MapWords,.-JoustInput_MapWords

.section .text.UzeboxInput_ReadAndApply,"ax",@progbits
.global UzeboxInput_ReadAndApply
.type UzeboxInput_ReadAndApply,@function
UzeboxInput_ReadAndApply:
    call UzeboxInput_ReadRaw
    movw r18,r22
    movw r20,r24
    lds r24,joust_buttons
    com r24
    and r24,r18
    lds r25,joust_pressed
    or r24,r25
    sts joust_pressed,r24
    lds r24,joust_buttons+1
    com r24
    and r24,r20
    lds r25,joust_pressed+1
    or r24,r25
    sts joust_pressed+1,r24
    sts joust_buttons,r18
    sts joust_buttons+1,r20
    call .Lmap_words
    sts joust_native_input,r22
    sts joust_native_input+1,r23
    sts joust_native_input+2,r24
    sts joust_native_input+3,r25
    ret
.size UzeboxInput_ReadAndApply,.-UzeboxInput_ReadAndApply

#ifndef JOUST_TEST_RAW_STUB
/* The game-private kernel stores eight bits per port. The mapper clobbers only
 * r18, r24/r25 and T; P0 in r22/r23 survives mapping P1. Four-byte struct ABI.
 * No extra atomicity is introduced: the original reader also sampled each pad
 * separately and allowed the controller ISR between its two reads. */
.section .text.UzeboxInput_ReadRaw,"ax",@progbits
.global UzeboxInput_ReadRaw
.type UzeboxInput_ReadRaw,@function
UzeboxInput_ReadRaw:
    lds r24,joypad1_status_lo
    call JoustMapController8
    movw r22,r24
    lds r24,joypad2_status_lo
    jmp JoustMapController8
.size UzeboxInput_ReadRaw,.-UzeboxInput_ReadRaw
#endif
