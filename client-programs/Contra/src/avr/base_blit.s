/* Sprite rows for the Base 1 program. r25:r24 = scratch, r23:r22 = flash, r20 =
 * bytes; two pixels per byte, 0 is transparent. GPL-3.0-or-later. */
.section .text.base_blit,"ax",@progbits
.global BaseBlit,BaseBlitFlip,BaseBlitBehind
.macro BLEND next
    mov r21,r18
    andi r21,0x0f
    breq 2f
    cpi r18,0x10
    brlo 3f
    st X+,r18
    dec r20
    brne \next
    ret
2:  tst r18             /* right pixel clear */
    breq 4f
    ld r19,X
    andi r19,0x0f
    or r18,r19
    st X+,r18
    dec r20
    brne \next
    ret
3:  ld r19,X            /* left pixel clear */
    andi r19,0xf0
    or r18,r19
    st X+,r18
    dec r20
    brne \next
    ret
4:  adiw r26,1
    dec r20
    brne \next
    ret
.endm
BaseBlit:
    movw r26,r24
    movw r30,r22
1:  lpm r18,Z+
    BLEND 1b
BaseBlitFlip:           /* from points at the last byte; read it backwards */
    movw r26,r24
    movw r30,r22
1:  lpm r18,Z
    sbiw r30,1
    swap r18
    BLEND 1b
/* One pixel to the right: writes r20+1 bytes. r18 bit 0 = mirrored. */
.macro OVER
    tst r18
    breq 8f
    ld r19,X
    mov r24,r18
    andi r24,0x0f
    brne 6f
    mov r24,r19
    andi r24,0x0f
    or r18,r24
6:  cpi r18,0x10
    brsh 7f
    andi r19,0xf0
    or r18,r19
7:  st X,r18
8:  adiw r26,1
.endm
.macro SHIFT
    mov r23,r18
    andi r23,0xf0
    andi r18,0x0f
    or r18,r21
    mov r21,r23
.endm
BaseBlitShift:
    movw r26,r24
    movw r30,r22
    ldi r21,0
    sbrc r18,0
    rjmp 2f
1:  lpm r18,Z+
    swap r18
    SHIFT
    OVER
    dec r20
    brne 1b
    rjmp 3f
2:  lpm r18,Z
    sbiw r30,1
    SHIFT
    OVER
    dec r20
    brne 2b
3:  mov r18,r21
    OVER
    ret
/* Behind the scenery: only over black. r18 = mirrored. */
BaseBlitBehind:
    movw r26,r24
    movw r30,r22
    mov r22,r18
1:  tst r22
    brne 2f
    lpm r18,Z+
    rjmp 3f
2:  lpm r18,Z
    sbiw r30,1
    swap r18
3:  ld r19,X
    mov r21,r18
    andi r21,0x0f
    breq 4f
    mov r23,r19
    andi r23,0x0f
    cpi r23,1
    brne 4f
    andi r19,0xf0
    or r19,r21
4:  andi r18,0xf0
    breq 5f
    mov r23,r19
    andi r23,0xf0
    cpi r23,0x10
    brne 5f
    andi r19,0x0f
    or r19,r18
5:  st X+,r19
    dec r20
    brne 1b
    ret

/* BaseCompose(r25:r24 = what this buffer showed last, r22 = its first row).
 * For each of 112 rows: join the cells that were or are covered by sprites into
 * runs, read each run of the clean picture, lay the sprites over it in drawing
 * order, and write it to the buffer.
 *  r3:r2 stale row   r5:r4 fresh row   r7:r6 first-object list   r8 row
 *  r9 buffer         r17:r16 cells     r10 run end   r11 run start  r12 bytes
 *  r13 live objects  r14 one ended     r15 loop count */
.global BaseCompose
.equ O_H,1
.equ O_X,2
.equ O_W,3
.equ O_STEP,4
.equ O_FLAGS,5
.equ O_FROM,6
.macro OBJECT reg          /* Z = objects + 8*reg */
    ldi r24,8
    mul \reg,r24
    movw r30,r0
    clr r1
    subi r30,lo8(-(base_objects))
    sbci r31,hi8(-(base_objects))
.endm
.macro BUS                 /* keep transfers clear of the visible lines */
1:  lds r24,sync_phase
    tst r24
    breq 2f
    lds r24,video_ready
    tst r24
    breq 2f
    lds r24,sync_pulse
    subi r24,8
    cpi r24,227
    brlo 1b
2:  ldi r24,1
    sts video_busy,r24
.endm
BaseCompose:
    .irp r,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,28,29
    push r\r
    .endr
    movw r2,r24
    mov r9,r22
    ldi r24,lo8(base_rows+448)
    ldi r25,hi8(base_rows+448)
    movw r4,r24
    ldi r24,lo8(base_first)
    ldi r25,hi8(base_first)
    movw r6,r24
    clr r8
    clr r13
.Lrow:
    movw r26,r6
    ld r20,X+
    movw r6,r26
    cpi r20,255
    brne .Linsert
.Lcells:
    movw r26,r4
    ld r16,X+
    ld r17,X+
    movw r4,r26
    movw r30,r2
    ld r24,Z
    ldd r25,Z+1
    st Z+,r16
    st Z+,r17
    movw r2,r30
    or r16,r24
    or r17,r25
    mov r24,r16
    or r24,r17
    brne .Lruns
.Lrow_end:
    inc r8
    ldi r24,112
    cpse r8,r24
    rjmp .Lrow
    .irp r,29,28,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2
    pop r\r
    .endr
    ret
.Linsert:                   /* keep the list in drawing order */
    ldi r28,lo8(base_live)
    ldi r29,hi8(base_live)
    add r28,r13
    adc r29,r1
    mov r15,r13
    inc r13
1:  tst r15
    breq 3f
    ld r24,-Y
    cp r24,r20
    brlo 2f
    std Y+1,r24
    dec r15
    rjmp 1b
2:  adiw r28,1
3:  st Y,r20
    ldi r30,lo8(base_next)
    ldi r31,hi8(base_next)
    add r30,r20
    adc r31,r1
    ld r20,Z
    cpi r20,255
    brne .Linsert
    rjmp .Lcells
.Lruns:
    clr r10
    clr r14
.Lrun:
    mov r18,r10
    tst r16
    brne 1f
    mov r16,r17
    clr r17
    subi r18,-32
1:  sbrc r16,0
    rjmp 3f
2:  lsr r17
    ror r16
    subi r18,-4
    sbrs r16,0
    rjmp 2b
3:  mov r11,r18
4:  lsr r17                 /* join runs up to two cells apart */
    ror r16
    subi r18,-4
    mov r24,r16
    andi r24,7
    brne 4b
    mov r10,r18
    sub r18,r11
    mov r12,r18
    BUS
    lds r24,base_clean
    lds r23,base_clean+1
    add r23,r8
    lds r22,base_clean+2
    add r22,r11
    ldi r20,lo8(base_work)
    ldi r21,hi8(base_work)
    mov r18,r12
    ldi r19,0
    call SpiRamReadInto
    sts video_busy,r1
    mov r15,r13
    tst r15
    breq .Lput
    ldi r28,lo8(base_live)
    ldi r29,hi8(base_live)
.Lobject:
    ld r18,Y+
    OBJECT r18
    ldd r24,Z+O_X
    cp r24,r11              /* a sprite lies in one run */
    brlo .Lnext
    cp r24,r10
    brsh .Lnext
    sub r24,r11
    ldi r25,0
    subi r24,lo8(-(base_work))
    sbci r25,hi8(-(base_work))
    ldd r20,Z+O_W
    ldd r21,Z+O_STEP
    ldd r18,Z+O_FLAGS
    ldd r22,Z+O_FROM
    ldd r23,Z+O_FROM+1
    movw r26,r22
    add r26,r21
    adc r27,r1
    sbrc r21,7
    dec r27
    std Z+O_FROM,r26
    std Z+O_FROM+1,r27
    ldd r19,Z+O_H
    dec r19
    std Z+O_H,r19
    brne 1f
    inc r14
1:  tst r18
    brne 2f
    rcall BaseBlit
    rjmp .Lnext
2:  sbrc r18,1
    rjmp 3f
    sbrc r18,2
    rjmp 4f
    rcall BaseBlitFlip
    rjmp .Lnext
4:  rcall BaseBlitShift
    rjmp .Lnext
3:  andi r18,1
    rcall BaseBlitBehind
.Lnext:
    dec r15
    brne .Lobject
.Lput:
    BUS
    ldi r24,0
    mov r23,r9
    add r23,r8
    mov r22,r11
    ldi r20,lo8(base_work)
    ldi r21,hi8(base_work)
    mov r18,r12
    ldi r19,0
    call SpiRamWriteFrom
    sts video_busy,r1
    lds r24,base_audio_due
    cpse r24,r1
    call BaseRefill
    mov r24,r16
    or r24,r17
    breq 1f
    rjmp .Lrun
1:  tst r14
    brne 2f
    rjmp .Lrow_end
2:  ldi r28,lo8(base_live)  /* drop the objects that ended on this row */
    ldi r29,hi8(base_live)
    movw r26,r28
    mov r15,r13
    clr r13
3:  ld r18,Y+
    OBJECT r18
    ldd r24,Z+O_H
    tst r24
    breq 4f
    st X+,r18
    inc r13
4:  dec r15
    brne 3b
    rjmp .Lrow_end
