.macro CS_ZERO target
    brne 1f
    rjmp \target
1:
.endm
.macro CS_NONZERO target
    breq 1f
    rjmp \target
1:
.endm
.macro CS_LOW target
    brsh 1f
    rjmp \target
1:
.endm
.macro CS_HIGH target
    brlo 1f
    rjmp \target
1:
.endm
.macro CS_LESS target
    brge 1f
    rjmp \target
1:
.endm
.macro CS_GE target
    brlt 1f
    rjmp \target
1:
.endm
.section .text.M18CollectSpriteColumns,"ax",@progbits
.global M18CollectSpriteColumns
#if M18_OPAQUE_CELLS
.global M18OpaqueCellMode
.equ M18OpaqueCellMode,1
#endif
.type M18CollectSpriteColumns,@function
M18CollectSpriteColumns: /* sprites24, count22, view20, line18, run16,
                         * fine14, active12, columns10 */
 .irp reg,r15,r16,r17,r28,r29
    push \reg
 .endr
#if M18_OPAQUE_CELLS
 .irp reg,r2,r3,r4,r5,r7,r13
    push \reg
 .endr
#endif
    movw r28,r24
    movw r26,r12
    mov r21,r16
    add r21,r18
    clr r16                 /* active count */
    clr r17                 /* touched count */
    clr r23                 /* slot */
.Lcs_sprite:
    cp r23,r22
    CS_HIGH .Lcs_done
    ldd r24,Y+15
    and r24,r20
    CS_ZERO .Lcs_next
    ldd r24,Y+8
    ldd r25,Y+9
    or r24,r25
    CS_ZERO .Lcs_invalid
    /* Each dimension is valid iff its unsigned byte minus one is <16.
     * OR combines both checks: zero underflows to 255 and sizes >16 retain
     * an upper bit. Keep the biased sizes for inclusive clipping endpoints.
     * This preserves all 1..16 shapes, including the optional mask collector.
     */
    ldd r19,Y+4
    dec r19
    ldd r0,Y+5
    dec r0
    mov r24,r19
    or r24,r0
    cpi r24,16
    CS_HIGH .Lcs_invalid
    ldd r24,Y+2
    ldd r25,Y+3
    add r24,r0
    adc r25,r1
    cp r24,r18
    cpc r25,r1
    CS_LESS .Lcs_next
    ldd r24,Y+2
    ldd r25,Y+3
    cp r24,r21
    cpc r25,r1
    CS_GE .Lcs_next
    ld r24,Y
    ldd r25,Y+1
    add r24,r14
    adc r25,r1
    movw r30,r24
    add r30,r19
    adc r31,r1
    cp r24,r14
    cpc r25,r1
    brge .Lcs_left
    mov r24,r14
    clr r25
.Lcs_left:
    ldi r19,239
    add r19,r14
    cp r30,r19
    cpc r31,r1
    brlt .Lcs_right
    mov r30,r19
    clr r31
.Lcs_right:
    cp r30,r24
    cpc r31,r25
    CS_LESS .Lcs_next
#if M18_OPAQUE_CELLS
    mov r4,r24             /* first visible world-X phase */
    mov r5,r30
    sub r5,r24
    inc r5                 /* clipped pixel count */
#endif
    .rept 3
        lsr r24
        lsr r30
    .endr
    mov r19,r24
    mov r15,r30
#if M18_OPAQUE_CELLS
    /* General formats retain rectangular coverage. Standard rabbits can
     * OR their intersecting mask rows, then test the three resulting bytes.
     * r8:9 supplies the transient map, initialized even for skipped cells. */
    ldi r24,7
    mov r13,r24
    ldd r24,Y+4
    ldd r25,Y+5
    or r24,r25             /* supported dimensions are already 1..16 */
    cpi r24,16
    CS_NONZERO .Lcs_mask_done
    ldd r24,Y+7
    andi r24,253           /* only default/explicit two-byte masks */
    CS_NONZERO .Lcs_mask_done
    ldd r30,Y+10
    ldd r31,Y+11
    mov r24,r30
    or r24,r31
    CS_ZERO .Lcs_mask_done
    ldd r24,Y+2
    ldd r25,Y+3
    tst r25
    brmi .Lcs_mask_start
    cp r18,r24
    brsh .Lcs_mask_start
    clr r25
    rjmp .Lcs_mask_end
.Lcs_mask_start:
    mov r25,r18
    sub r25,r24
.Lcs_mask_end:
    mov r24,r21
    ldd r0,Y+2
    sub r24,r0
    cpi r24,17
    brlo .Lcs_mask_end_ok
    ldi r24,16
.Lcs_mask_end_ok:
    ldd r0,Y+14
    sbrs r0,1
    rjmp .Lcs_mask_normal_y
    mov r0,r25
    ldi r25,16
    sub r25,r24
    sub r24,r0
    rjmp .Lcs_mask_address
.Lcs_mask_normal_y:
    sub r24,r25
.Lcs_mask_address:
    lsl r25
    add r30,r25
    adc r31,r1
    clr r2
    clr r3
.Lcs_mask_rows:
    lpm r0,Z+
    or r3,r0
    lpm r0,Z+
    or r2,r0
    dec r24
    brne .Lcs_mask_rows
    ldd r24,Y+14
    sbrs r24,0
    rjmp .Lcs_mask_clip
 .irp bit,0,1,2,3,4,5,6,7
    bst r2,\bit
    bld r25,7-\bit
    bst r3,\bit
    bld r24,7-\bit
 .endr
    mov r2,r24
    mov r3,r25
.Lcs_mask_clip:
    ldd r24,Y+0
    ldd r25,Y+1
    tst r25
    brpl .Lcs_mask_right
    neg r24
.Lcs_mask_left:
    lsl r2
    rol r3
    dec r24
    brne .Lcs_mask_left
.Lcs_mask_right:
    ldi r24,16
    sub r24,r5
    breq .Lcs_mask_project
    mov r25,r24
.Lcs_mask_trim_right:
    lsr r3
    ror r2
    dec r24
    brne .Lcs_mask_trim_right
.Lcs_mask_trim_back:
    lsl r2
    rol r3
    dec r25
    brne .Lcs_mask_trim_back
.Lcs_mask_project:
    mov r24,r4
    andi r24,7
    clr r25
    tst r24
    breq .Lcs_mask_bits
.Lcs_mask_phase:
    lsr r3
    ror r2
    ror r25
    dec r24
    brne .Lcs_mask_phase
.Lcs_mask_bits:
    clr r24
    tst r3
    breq 1f
    ori r24,1
1:  tst r2
    breq 2f
    ori r24,2
2:  tst r25
    breq 3f
    ori r24,4
3:  mov r13,r24
.Lcs_mask_done:
    tst r13
    CS_ZERO .Lcs_next
#endif
    st X+,r23
    inc r16
#if M18_OPAQUE_CELLS
    clr r7                 /* columns within one sprite are ascending */
#else
    movw r30,r10
    clr r24                /* keep the insertion pointer across columns */
#endif
.Lcs_col:
#if M18_OPAQUE_CELLS
    movw r30,r8
    add r30,r19
    adc r31,r1
    ldi r24,255
    st Z,r24
    sbrs r13,0
    rjmp .Lcs_col_next
    movw r30,r10
    mov r24,r7             /* resume at the previous insertion position */
    add r30,r24
    adc r31,r1
#endif
.Lcs_find:
    cp r24,r17
    brsh .Lcs_found
    ld r25,Z+
    cp r25,r19
    breq .Lcs_duplicate
    brsh .Lcs_before
    inc r24
    rjmp .Lcs_find
.Lcs_before:
    sbiw r30,1
.Lcs_found:
    cpi r17,12
    brlo .Lcs_room
    ldi r25,1
    sts m18_sprite_overflow,r25
    rjmp .Lcs_col_next
.Lcs_room:
    mov r25,r17
    sub r25,r24
    breq .Lcs_insert
    movw r30,r10
    add r30,r17
    adc r31,r1
.Lcs_shift:
    ld r0,-Z
    std Z+1,r0
    dec r25
    brne .Lcs_shift
.Lcs_insert:
    st Z+,r19
    inc r17
.Lcs_duplicate:
#if M18_OPAQUE_CELLS
    mov r7,r24
    inc r7                 /* the next column is strictly greater */
#else
    inc r24
#endif
.Lcs_col_next:
#if M18_OPAQUE_CELLS
    lsr r13
#endif
    cp r19,r15
    breq .Lcs_next
    inc r19
    rjmp .Lcs_col
.Lcs_invalid:
    ldd r24,Y+8
    ldd r25,Y+9
    or r24,r25
    ldd r25,Y+4
    or r24,r25
    ldd r25,Y+5
    or r24,r25
    breq .Lcs_next
    ldi r25,1
    sts m18_sprite_overflow,r25
.Lcs_next:
    adiw r28,16
    inc r23
    rjmp .Lcs_sprite
.Lcs_done:
    mov r24,r17
    mov r25,r16
#if M18_OPAQUE_CELLS
 .irp reg,r13,r7,r5,r4,r3,r2
    pop \reg
 .endr
#endif
 .irp reg,r29,r28,r17,r16,r15
    pop \reg
 .endr
    ret
.size M18CollectSpriteColumns,.-M18CollectSpriteColumns
