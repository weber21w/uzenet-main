/* Candidate command generation. sprite r25:r24, count r22, preview r21:r20.
 * r2 bank, r3 sequential tile, r4 count, r5 columns, r6 rows left,
 * r7 column, r8 base x, r9 row y, r10 tint plus private feet marker bit 0, r11 command flags,
 * r13:r12 remap, r15:r14 work, r16 flip, r17 mapped tile, r28 x.
 * DIRECT streams one transient cell to admission or the blitter; the
 * legacy command-tail path remains for the independent AVR oracle.
 * Only the candidate tail and planned_work change. Admission remains atomic
 * in the caller. All state is in registers; no permanent SRAM or setup pass.
 */
.section .text.JoustAppendCells,"ax",@progbits
.global JoustAppendCells
.type JoustAppendCells,@function
JoustAppendCells:
    push r2
    push r3
    push r4
    push r5
    push r6
    push r7
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    movw r28,r24
    mov r4,r22
    movw r12,r20
    ldd r24,Y+2
    call JoustUzebox_SpriteDescriptor
    tst r23
    brne 1f
    rjmp .Lappend_done
1:  mov r2,r23
    dec r2
    movw r30,r12
    mov r18,r12
    or r18,r13
    breq .Lappend_no_preview
    ldd r18,Z+4
    sub r18,r22
    mul r18,r25
    add r24,r0
    mov r3,r24
    clr r1
    ldd r18,Y+8
    andi r18,254
    ldd r19,Z+3
    cpi r19,255
    brne 2f
    ori r18,1
2:  ldd r19,Z+1
    subi r19,32
    mov r8,r19
    ldd r19,Z+2
    subi r19,16
    brsh 3f
    clr r19
3:  mov r9,r19
    rjmp .Lappend_dimensions
.Lappend_no_preview:
    ldd r18,Y+3
    sub r18,r22
    mul r18,r25
    add r24,r0
    mov r3,r24
    clr r1
    ldd r18,Y+8
    ldd r8,Y+4
    ldd r9,Y+5
.Lappend_dimensions:
    mov r16,r18
    andi r16,1
    andi r18,192
    mov r10,r18
    ld r19,Y
    cpi r19,9
    brne .Lappend_type_ready
    ldi r19,1
    or r10,r19
.Lappend_type_ready:
    mov r11,r2
    swap r11
    lsl r11
    lsl r11
    or r11,r16
    mov r18,r10
    tst r18
    brne .Lappend_special
    ld r18,Y
    cpi r18,8
    brne 4f
.Lappend_special:
    ldi r18,2
    or r11,r18
4:  ldd r18,Y+6
    mov r19,r18
    andi r19,7
    lsr r18
    lsr r18
    lsr r18
    tst r19
    breq 5f
    inc r18
5:  mov r5,r18
    ldd r18,Y+7
    mov r19,r18
    andi r19,7
    lsr r18
    lsr r18
    lsr r18
    tst r19
    breq 6f
    inc r18
6:  mov r6,r18
    tst r5
    breq .Lappend_empty
    tst r6
    brne 7f
.Lappend_empty:
    rjmp .Lappend_done
7:  mov r18,r2
    cpi r18,3
    breq 8f
    ldi r18,32
    sub r3,r18
8:  mov r18,r2
    lsl r18
    ldi r30,lo8(JoustNativeSpriteRemaps)
    ldi r31,hi8(JoustNativeSpriteRemaps)
    add r30,r18
    adc r31,r1
    lpm r12,Z+
    lpm r13,Z
    ldi r30,lo8(JoustNativeWork)
    ldi r31,hi8(JoustNativeWork)
    add r30,r18
    adc r31,r1
    lpm r14,Z+
    lpm r15,Z
    clr r7
.Lappend_cell:
    movw r30,r12
    add r30,r3
    adc r31,r1
    lpm r17,Z
    inc r3
    cpi r17,255
    brne 9f
    rjmp .Lappend_next
9:  mov r20,r7
    tst r16
    breq .Lappend_x_forward
    tst r2
    breq .Lappend_x_actor
    mov r20,r5
    dec r20
    sub r20,r7
    rjmp .Lappend_x_forward
.Lappend_x_actor:
    neg r20
.Lappend_x_forward:
    lsl r20
    lsl r20
    lsl r20
    add r20,r8
    cpi r20,160
    brlo .Lappend_x_visible
    cpi r20,248
    brsh .Lappend_x_visible
    rjmp .Lappend_next
.Lappend_x_visible:
    mov r18,r9
    cpi r18,FRAME_LINES
    brlo 10f
    rjmp .Lappend_next
10: mov r28,r20
    mov r24,r2
    mov r22,r17
    call JoustSpriteCoverage
    tst r24
    brne 11f
    rjmp .Lappend_next
11: mov r29,r24
#if JOUST_DIRECT_OBJECTS
    ldi r18,254
#else
    ldi r18,MAX_SPRITES
#if WITH_UZENET
    lds r19,joust_frontend_mode
    cpi r19,3
    brne 12f
    subi r18,4
#endif
12:
#endif
    cp r4,r18
    brlo .Lappend_admit
    ldi r18,255
    mov r4,r18
    rjmp .Lappend_done
.Lappend_admit:
#if JOUST_DIRECT_OBJECTS
    lds r18,joust_native_stream_phase
    tst r18
    brne .Lappend_publish
#endif
    movw r30,r14
    add r30,r17
    adc r31,r1
    lpm r18,Z
    mov r19,r18
    andi r18,31
    sbrs r28,0
    rjmp .Lappend_even
    swap r19
    lsr r19
    andi r19,7
    add r18,r19
    rjmp .Lappend_extra
.Lappend_even:
    subi r18,-2
.Lappend_extra:
    sbrs r11,1
    rjmp .Lappend_work
    ldi r19,20
    sbrc r10,0
    rjmp 13f
    tst r10
    breq 13f
    ldi r19,12
13: add r18,r19
.Lappend_work:
    lds r24,planned_work
    lds r25,planned_work+1
    add r24,r18
    adc r25,r1
    sts planned_work,r24
    sts planned_work+1,r25
#if JOUST_DIRECT_OBJECTS
.Lappend_publish:
    ldi r30,lo8(joust_native_command)
    ldi r31,hi8(joust_native_command)
#else
    ldi r18,4
    mul r4,r18
    movw r30,r0
    clr r1
    subi r30,lo8(-(sprites))
    sbci r31,hi8(-(sprites))
#endif
    st Z+,r28
    st Z+,r9
    mov r18,r10
    andi r18,192
    or r18,r17
    st Z+,r18
    mov r18,r29
    or r18,r11
    st Z,r18
#if JOUST_DIRECT_OBJECTS
    call JoustStreamCell
#endif
    inc r4
.Lappend_next:
    inc r7
    cp r7,r5
    brsh 14f
    rjmp .Lappend_cell
14: dec r6
    breq .Lappend_done
    ldi r18,8
    add r9,r18
    clr r7
    rjmp .Lappend_cell
.Lappend_done:
    mov r24,r4
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    pop r7
    pop r6
    pop r5
    pop r4
    pop r3
    pop r2
    ret
.size JoustAppendCells,.-JoustAppendCells
