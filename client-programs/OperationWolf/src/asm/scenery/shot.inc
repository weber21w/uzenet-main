/* Confirmed weapon event. ABI: r24=0 bullet, nonzero grenade.
 * Uses only AVR caller-saved registers; never touches SPI or combat state. */
.section .text.WolfSceneryShot,"ax",@progbits
.global WolfSceneryShot
.type WolfSceneryShot,@function
WolfSceneryShot:
    lds r25,wolf_game+0x5a
    tst r25
    breq 1f
    ret
1:  tst r24
    breq 2f
    ldi r25,2
2:  lds r18,wolf_game+0x103
    lds r19,wolf_game+0x104
    lds r24,wolf_game+0x1a3
    add r18,r24
    adc r19,r1
    .rept 3
    lsr r19
    ror r18
    .endr
    andi r18,127
    lds r19,wolf_game+0x1a2
    .rept 3
    lsr r19
    .endr
    add r18,r25
    add r19,r25
    lsl r25
    lds r20,wolf_game+0x102
    ldi r26,lo8(wolf_scenery_pending)
    ldi r27,hi8(wolf_scenery_pending)
    ldi r30,lo8(regions)
    ldi r31,hi8(regions)
    ldi r21,1
    ldi r24,32
    mov r0,r24
.Lscenery_region:
    lpm r22,Z+
    cp r22,r20
    breq 3f
    adiw r30,4
    rjmp .Lscenery_next
3:  lpm r22,Z+
    lpm r23,Z+
    sub r23,r22
    add r23,r25
    mov r24,r18
    sub r24,r22
    andi r24,127
    cp r24,r23
    brlo 4f
    adiw r30,2
    rjmp .Lscenery_next
4:  lpm r22,Z+
    lpm r23,Z+
    sub r23,r22
    add r23,r25
    mov r24,r19
    sub r24,r22
    cp r24,r23
    brsh .Lscenery_next
    ld r22,X
    or r22,r21
    st X,r22
.Lscenery_next:
    lsl r21
    brne 5f
    ldi r21,1
    adiw r26,1
5:  dec r0
    brne .Lscenery_region
    ret
.size WolfSceneryShot,.-WolfSceneryShot
