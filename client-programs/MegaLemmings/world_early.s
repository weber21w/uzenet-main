/* Small terrain/cache workers packed into audio-table alignment space.
 * Foreground only; SPI operations use the existing timed kernel routines. */
.section .text.World_ApplyCircleTile,"ax",@progbits
.global World_ApplyCircleTile
.type World_ApplyCircleTile,@function
World_ApplyCircleTile:
    /* solid=r25:24, signed local center x=r22/y=r20, radius=r18,
     * valid width/height nibbles=r16. Radius is clamped to 1..11 by C;
     * intersecting tiles put either center coordinate in -11..18.
     * No calls or stack. r16 is read-only; MUL's r1 is cleared before
     * any branch that leaves the arithmetic sequence.
     */
    movw r26,r24
    mul r18,r18
    mov r18,r0
    clr r1
    clr r24
    clr r25
.Lcircle_row:
    movw r30,r26
    adiw r30,16
    st Z,r1
    mov r19,r16
    swap r19
    andi r19,15
    cp r25,r19
    brlo .Lcircle_dy
    rjmp .Lcircle_next
.Lcircle_dy:
    mov r19,r25
    sub r19,r20
    sbrc r19,7
    neg r19
    mul r19,r19
    movw r30,r0
    clr r1
    clr r21
    clr r23
.Lcircle_pixel:
    lsl r23
    mov r19,r16
    andi r19,15
    cp r21,r19
    brcc .Lcircle_skip
    mov r19,r21
    sub r19,r22
    sbrc r19,7
    neg r19
    mul r19,r19
    add r0,r30
    adc r1,r31
    mov r19,r1
    clr r1
    tst r19
    brne .Lcircle_skip
    cp r18,r0
    brlo .Lcircle_skip
    ori r23,1
.Lcircle_skip:
    inc r21
    cpi r21,8
    brne .Lcircle_pixel
    /* Apply the circle row to solid, preserving all steel bits. */
    movw r30,r26
    adiw r30,8
    ld r0,Z
    com r0
    and r23,r0
    ld r19,X
    and r23,r19
    eor r19,r23
    st X,r19
    movw r30,r26
    adiw r30,16
    st Z,r23
    ldi r21,8
.Lcircle_count:
    lsr r23
    brcc .Lcircle_no_count
    inc r24
.Lcircle_no_count:
    dec r21
    brne .Lcircle_count
.Lcircle_next:
    adiw r26,1
    inc r25
    cpi r25,8
    breq .Lcircle_done
    rjmp .Lcircle_row
.Lcircle_done:
    ret
.size World_ApplyCircleTile,.-World_ApplyCircleTile

/* Reduce r23:22 modulo resident span r19:18. Normal contacts need at most
 * one subtraction. The bounded fallback preserves C's unsigned 16-bit
 * numerator semantics even for coordinates outside the resident world.
 * Resident spans <=608 make the 16-bit restoring remainder safe. */
.macro occurrence_mod
    cp r22,r18
    cpc r23,r19
    brlo .Locmod_done\@
    sub r22,r18
    sbc r23,r19
    cp r22,r18
    cpc r23,r19
    brlo .Locmod_done\@
    clr r24
    clr r25
    ldi r27,16
.Locmod_bit\@:
    lsl r22
    rol r23
    rol r24
    rol r25
    cp r24,r18
    cpc r25,r19
    brlo .Locmod_next\@
    sub r24,r18
    sbc r25,r19
.Locmod_next\@:
    dec r27
    brne .Locmod_bit\@
    movw r22,r24
.Locmod_done\@:
.endm

.section .text.World_OccurrenceContains,"ax",@progbits
.global World_OccurrenceContains
.type World_OccurrenceContains,@function
World_OccurrenceContains:
    /* o=r25:24, x=r23:22, y=r21:20. Leaf, no saved registers. */
    movw r30,r24
    lds r26,loadChunk+4
    ld r24,Z
    ldd r25,Z+1
    sbrs r26,0
    rjmp .Loccontains_x_plain
    lds r18,loadChunk
    lds r19,loadChunk+1
    mov r27,r18
    or r27,r19
    breq .Loccontains_no
    add r22,r18
    adc r23,r19
    sub r22,r24
    sbc r23,r25
    occurrence_mod
    rjmp .Loccontains_x_test
.Loccontains_x_plain:
    sub r22,r24
    sbc r23,r25
    brlo .Loccontains_no
.Loccontains_x_test:
    ldd r27,Z+3
    cp r22,r27
    cpc r23,r1
    brlo .Loccontains_y
.Loccontains_no:
    clr r24
    ret
.Loccontains_y:
    movw r22,r20
    ldd r24,Z+2
    clr r25
    sbrs r26,1
    rjmp .Loccontains_y_plain
    lds r18,loadChunk+2
    lds r19,loadChunk+3
    mov r27,r18
    or r27,r19
    breq .Loccontains_no
    add r22,r18
    adc r23,r19
    sub r22,r24
    sbc r23,r25
    occurrence_mod
    rjmp .Loccontains_y_test
.Loccontains_y_plain:
    sub r22,r24
    sbc r23,r25
    brlo .Loccontains_no
.Loccontains_y_test:
    ldd r27,Z+4
    cp r22,r27
    cpc r23,r1
    brsh .Loccontains_no
    ldi r24,1
    ret
.size World_OccurrenceContains,.-World_OccurrenceContains


.section .text.World_HazardFlushRun,"ax",@progbits
.global World_HazardFlushRun
.type World_HazardFlushRun,@function
World_HazardFlushRun:
    /* type=r24, start=r22, len=r20, out=r19:18,
     * outCount=r17:16, count=r15:14, writeAddr=r13:12, overflow=r11:10.
     * All pointer arguments in saved registers remain untouched. SPI's ABI
     * preserves them too, so this worker needs neither saves nor locals. */
    mov r0,r24
    subi r24,1
    cpi r24,2
    brsh .Lhazbatch_done
    movw r30,r14
    ld r24,Z
    ldd r25,Z+1
    ldi r23,1
    cpi r24,241
    cpc r25,r23
    brlo .Lhazbatch_append
    movw r30,r10
    ldi r24,1
    st Z,r24
    ret
.Lhazbatch_append:
    movw r30,r16
    ld r21,Z
    lsl r21
    movw r30,r18
    add r30,r21
    adc r31,r1
    ldi r23,2
    cp r0,r23
    brne .Lhazbatch_water
    ori r22,128
.Lhazbatch_water:
    st Z+,r22
    st Z,r20
    movw r30,r16
    ld r21,Z
    inc r21
    st Z,r21
    movw r30,r14
    adiw r24,1
    st Z,r24
    std Z+1,r25
    cpi r21,8
    brne .Lhazbatch_done
    movw r20,r18
    movw r30,r12
    ld r22,Z
    ldd r23,Z+1
    ldi r18,16
    clr r19
    ldi r24,1
    call SpiRamWriteFrom
    movw r30,r12
    ld r24,Z
    ldd r25,Z+1
    adiw r24,16
    st Z,r24
    std Z+1,r25
    movw r30,r16
    st Z,r1
.Lhazbatch_done:
    ret
.size World_HazardFlushRun,.-World_HazardFlushRun


.section .text.World_SolidCacheInit,"ax",@progbits
.global World_SolidCacheInit
.type World_SolidCacheInit,@function
World_SolidCacheInit:
    movw r30,r24
    or r24,r25
    breq .Linit_done
    ldi r18,4
    ldi r19,255
.Linit_next:
    st Z+,r19
    st Z,r19
    adiw r30,9
    dec r18
    brne .Linit_next
.Linit_done:
    ret
.size World_SolidCacheInit,.-World_SolidCacheInit

