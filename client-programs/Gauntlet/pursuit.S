/* Byte-accurate target direction and distance; wrap=1 uses the slime/
 * teleporter's 240-half-pixel vertical world, wrap=0 the original s8 delta. */
#if !GAUNTLET_C_REFERENCE
.section .text.Pursuit,"ax",@progbits
.global Pursuit
.type Pursuit,@function
Pursuit:
    mov r21,r24
    movw r30,r22
    ldd r0,Z+2
    lds r24,player_px
    lds r25,player_px+1
    lsr r25
    ror r24
    ld r18,Z+
    lsl r18
    lsl r18
    sub r24,r18
    mov r22,r24
    clr r23
    sbrc r24,7
    neg r24
    mov r18,r24
    cpi r18,4
    brlo 1f
    ldi r23,1
    sbrc r22,7
    ldi r23,255
1:  lds r24,player_py
    lds r25,player_py+1
    lsr r25
    ror r24
    ld r19,Z
    lsl r19
    lsl r19
    sub r24,r19
    sbc r25,r1
    tst r20
    breq .Lpursuit_y_byte
    cpi r24,120
    cpc r25,r1
    brlt 1f
    subi r24,240
    sbci r25,0
    rjmp .Lpursuit_y_byte
1:  ldi r19,255
    cpi r24,137
    cpc r25,r19
    brge 1f
    subi r24,lo8(-240)
1:
.Lpursuit_y_byte:
    mov r22,r24
    sbrc r24,7
    neg r24
    clr r20
    cpi r24,4
    brlo 1f
    ldi r20,1
    sbrc r22,7
    ldi r20,255
1:  add r18,r24
    mov r25,r18
    mov r24,r20
    lsl r24
    add r24,r20
    add r24,r23
    subi r24,-4
    ldi r30,lo8(.Lpursuit_faces)
    ldi r31,hi8(.Lpursuit_faces)
    add r30,r24
    adc r31,r1
    lpm r24,Z
    lds r18,player_effects
    sbrs r18,0
    rjmp .Lpursuit_repel
    mov r24,r21
    lds r18,game_frame+1
    eor r24,r18
    eor r24,r0
    andi r24,7
.Lpursuit_repel:
    lds r18,player_repellent
    tst r18
    breq 1f
    subi r24,-4
    andi r24,7
1:  ret
.size Pursuit,.-Pursuit
.section .progmem.pursuit,"a",@progbits
.global PursuitFaces
PursuitFaces:
.Lpursuit_faces:
    .byte 5,4,3,6,4,2,7,0,1
#endif
