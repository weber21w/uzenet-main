/* AVR-GCC ABI. Foreground only; interrupts remain enabled. All SPI accesses
 * use the existing timed kernel routines. Layout assumptions are checked in
 * world.c. r1 is restored immediately after MUL, before every external call.
 */
/* Match wrappedDelta's single signed adjustment, including odd-span ties.
 * delta=r25:24, span=r19:18. Clobbers r23:22, preserves r20 wrap flags. */
.macro exit_wrap bit
    sbrs r20,\bit
    rjmp .Lexit_wrap_done\@
    mov r22,r18
    or r22,r19
    breq .Lexit_wrap_done\@
    movw r22,r18
    lsr r23
    ror r22
    cp r22,r24
    cpc r23,r25
    brlt .Lexit_wrap_sub\@
    com r22
    com r23
    subi r22,255
    sbci r23,255
    cp r24,r22
    cpc r25,r23
    brge .Lexit_wrap_done\@
    add r24,r18
    adc r25,r19
    rjmp .Lexit_wrap_done\@
.Lexit_wrap_sub\@:
    sub r24,r18
    sbc r25,r19
.Lexit_wrap_done\@:
.endm

.section .text.World_ExitFromHeader,"ax",@progbits
.global World_ExitFromHeader
.type World_ExitFromHeader,@function
World_ExitFromHeader:
    /* x=r25:24, y=r23:22, validated mutable header=r21:20.
     * Its dead magic bytes receive each exit's four coordinate bytes. */
    movw r30,r20
    or r20,r21
    breq .Lexit_empty
    ldd r18,Z+5
    tst r18
    brne .Lexit_enter
.Lexit_empty:
    clr r24
    ret
.Lexit_enter:
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    push r16
    movw r10,r24
    movw r12,r22
    movw r14,r30
    ldd r18,Z+4
    ldi r19,5
    mul r18,r19
    movw r8,r0
    clr r1
    ldi r18,lo8(0xf988)
    add r8,r18
    ldi r18,hi8(0xf988)
    adc r9,r18
    clr r16
.Lexit_read:
    movw r22,r8
    movw r20,r14
    ldi r18,4
    clr r19
    clr r24
    call SpiRamReadInto
    movw r30,r14
    ld r18,Z
    ldd r19,Z+1
    movw r24,r10
    sub r24,r18
    sbc r25,r19
    lds r20,loadChunk+4
    lds r18,loadChunk
    lds r19,loadChunk+1
    exit_wrap 0
    adiw r24,3
    cpi r24,6
    cpc r25,r1
    brsh .Lexit_next
    ldd r18,Z+2
    ldd r19,Z+3
    movw r24,r12
    sub r24,r18
    sbc r25,r19
    lds r18,loadChunk+2
    lds r19,loadChunk+3
    exit_wrap 1
    adiw r24,3
    cpi r24,6
    cpc r25,r1
    brsh .Lexit_next
    mov r24,r16
    cpi r24,2
    brlo .Lexit_match
    ldi r24,2
.Lexit_match:
    inc r24
    rjmp .Lexit_done
.Lexit_next:
    inc r16
    ldd r18,Z+5
    cp r16,r18
    breq .Lexit_miss
    ldi r18,4
    add r8,r18
    adc r9,r1
    rjmp .Lexit_read
.Lexit_miss:
    clr r24
.Lexit_done:
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    ret
.size World_ExitFromHeader,.-World_ExitFromHeader

.section .text.World_AnimateHazardRuns,"ax",@progbits
.global World_AnimateHazardRuns
.type World_AnimateHazardRuns,@function
World_AnimateHazardRuns:
    /* row=r25:24, y=r22, phase=r20, records=r19:18, count=r16.
     * Foreground SRAM only. Preserve dark-blue nibbles and adjacent pixels.
     * Every selected pixel has the same parity; stride is four bytes. */
    mov r21,r16
    tst r21
    breq .Lhazpix_empty
    movw r30,r18
    mov r18,r24
    or r18,r25
    brne .Lhazpix_enter
.Lhazpix_empty:
    ret
.Lhazpix_enter:
    push r28
    push r29
    movw r28,r24
    andi r20,3
    mov r24,r20
    lsl r24
    add r24,r22
    andi r24,7
    mov r25,r22
    lsl r25
    add r25,r20
    andi r25,7
    ldi r22,12
    ldi r23,10
    sbrs r20,0
    rjmp .Lhazpix_record
    ldi r22,7
    ldi r23,8
.Lhazpix_record:
    ld r18,Z+
    ld r19,Z+
    mov r20,r18
    andi r20,127
    cpi r20,96
    brsh .Lhazpix_next
    tst r19
    breq .Lhazpix_next
    ldi r26,96
    sub r26,r20
    cp r19,r26
    brlo .Lhazpix_clipped
    mov r19,r26
.Lhazpix_clipped:
    mov r26,r24
    mov r0,r22
    sbrc r18,7
    mov r26,r25
    sbrc r18,7
    mov r0,r23
    cp r26,r19
    brsh .Lhazpix_next
    sub r19,r26
    add r20,r26
    mov r18,r20
    lsr r20
    movw r26,r28
    add r26,r20
    adc r27,r1
    sbrc r18,0
    rjmp .Lhazpix_odd
    swap r0
.Lhazpix_even:
    ld r20,X
    mov r18,r20
    andi r18,240
    cpi r18,16
    breq .Lhazpix_even_keep
    andi r20,15
    or r20,r0
    st X,r20
.Lhazpix_even_keep:
    subi r19,8
    brlo .Lhazpix_next
    breq .Lhazpix_next
    adiw r26,4
    rjmp .Lhazpix_even
.Lhazpix_odd:
    ld r20,X
    mov r18,r20
    andi r18,15
    cpi r18,1
    breq .Lhazpix_odd_keep
    andi r20,240
    or r20,r0
    st X,r20
.Lhazpix_odd_keep:
    subi r19,8
    brlo .Lhazpix_next
    breq .Lhazpix_next
    adiw r26,4
    rjmp .Lhazpix_odd
.Lhazpix_next:
    dec r21
    breq .Lhazpix_done
    rjmp .Lhazpix_record
.Lhazpix_done:
    pop r29
    pop r28
    ret
.size World_AnimateHazardRuns,.-World_AnimateHazardRuns

.section .text.World_FindTriggerHash,"ax",@progbits
.global World_FindTriggerHash
.type World_FindTriggerHash,@function
World_FindTriggerHash:
    /* ti=r25:24, non-null result=r23:22. Read packed entries directly
     * into result; restore the empty sentinel on a miss. No local buffer. */
    mov r18,r22
    or r18,r23
    brne .Lhash_enter
    clr r24
    ret
.Lhash_enter:
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    movw r16,r22
    movw r18,r24
    subi r18,255
    sbci r19,255
    movw r14,r18
    ldi r18,37
    mul r24,r18
    mov r12,r0
    clr r1
    lsr r25
    ror r24
    lsr r25
    ror r24
    lsr r25
    ror r24
    eor r12,r24
    clr r13
.Lhash_probe:
    mov r22,r12
    ldi r23,3
    mul r22,r23
    movw r22,r0
    clr r1
    subi r22,lo8(-(0xf8d6))
    sbci r23,hi8(-(0xf8d6))
    movw r20,r16
    ldi r18,3
    clr r19
    ldi r24,1
    call SpiRamReadInto
    movw r30,r16
    ld r18,Z
    ldd r19,Z+1
    mov r20,r19
    andi r20,7
    mov r21,r18
    or r21,r20
    breq .Lhash_empty
    cp r18,r14
    cpc r20,r15
    breq .Lhash_found
    inc r12
    inc r13
    brne .Lhash_probe
.Lhash_empty:
    ldi r18,255
    st Z+,r18
    st Z+,r18
    st Z,r1
    clr r24
    rjmp .Lhash_done
.Lhash_found:
    ldd r20,Z+2
    lsr r19
    lsr r19
    lsr r19
    sbrc r20,0
    ori r19,32
    st Z+,r19
    mov r19,r20
    lsr r19
    andi r19,63
    cpi r19,63
    brne .Lhash_second
    ldi r19,255
.Lhash_second:
    st Z+,r19
    clr r24
    sbrc r20,7
    inc r24
    st Z,r24
    ldi r24,1
.Lhash_done:
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    ret
.size World_FindTriggerHash,.-World_FindTriggerHash

.section .text.World_ReadOccurrence,"ax",@progbits
.global World_ReadOccurrence
.type World_ReadOccurrence,@function
World_ReadOccurrence:
    /* h=r25:24, index=r22, output=r21:20 (seven bytes).
     * Read directly into output, then expand all fields from registers.
     * Only the output pointer survives SPI; no local byte buffer. */
    mov r18,r20
    or r18,r21
    breq .Loccurr_invalid
    movw r30,r24
    ldd r18,Z+6
    cpi r18,3
    brlo .Loccurr_invalid
    ldd r18,Z+7
    cp r22,r18
    brsh .Loccurr_invalid
    rjmp .Loccurr_read
.Loccurr_invalid:
    clr r24
    ret
.Loccurr_read:
    ldi r19,5
    mul r22,r19
    movw r22,r0
    clr r1
    ldd r18,Z+4
    mul r18,r19
    add r22,r0
    adc r23,r1
    clr r1
    ldd r18,Z+5
    ldi r19,4
    mul r18,r19
    add r22,r0
    adc r23,r1
    clr r1
    subi r22,lo8(-(0xf988))
    sbci r23,hi8(-(0xf988))
    push r16
    push r17
    movw r16,r20
    ldi r18,5
    clr r19
    clr r24
    call SpiRamReadInto
    movw r30,r16
    ldd r18,Z+1
    ldd r19,Z+2
    ldd r20,Z+3
    ldd r21,Z+4
    std Z+6,r21
    mov r21,r18
    andi r21,3
    std Z+1,r21
    lsr r18
    lsr r18
    mov r21,r19
    swap r21
    lsl r21
    lsl r21
    andi r21,0xc0
    or r18,r21
    std Z+2,r18
    mov r18,r19
    lsr r18
    lsr r18
    andi r18,31
    inc r18
    std Z+3,r18
    mov r18,r20
    andi r18,15
    lsl r18
    sbrc r19,7
    ori r18,1
    inc r18
    std Z+4,r18
    swap r20
    andi r20,3
    std Z+5,r20
    clr r24
    cpi r20,3
    breq .Loccurr_done
    inc r24
.Loccurr_done:
    pop r17
    pop r16
    ret
.size World_ReadOccurrence,.-World_ReadOccurrence

.section .text.World_CacheSolid,"ax",@progbits
.global World_CacheSolid
.type World_CacheSolid,@function
World_CacheSolid:
    ldi r27,3
    rjmp .Lcache_common
.global World_ProbeSolid
.type World_ProbeSolid,@function
World_ProbeSolid:
    clr r27
.Lcache_common:
    /* c=r25:24, x=r23:22, signed y=r21:20. Hits save no registers. */
    movw r30,r24
    or r24,r25
    breq .Lcache_empty
    sbrc r21,7
    rjmp .Lcache_empty
    lds r18,loadChunk
    lds r19,loadChunk+1
    cp r22,r18
    cpc r23,r19
    brcc .Lcache_empty
    lds r18,loadChunk+2
    lds r19,loadChunk+3
    cp r20,r18
    cpc r21,r19
    brcc .Lcache_empty
    mov r19,r22
    andi r19,7
    ldi r18,128
.Lcache_bit:
    tst r19
    breq .Lcache_index
    lsr r18
    dec r19
    rjmp .Lcache_bit
.Lcache_index:
    mov r24,r20
    andi r24,7
    lsr r23
    ror r22
    lsr r23
    ror r22
    lsr r23
    ror r22
    /* Valid resident y is <200, so its high byte is zero. */
    lsr r20
    lsr r20
    lsr r20
    ldi r19,76
    mul r20,r19
    add r22,r0
    adc r23,r1
    clr r1
    mov r19,r22
    and r19,r27
    ldi r20,10
    mul r19,r20
    add r30,r0
    adc r31,r1
    clr r1
    ld r19,Z
    ldd r20,Z+1
    cp r22,r19
    cpc r23,r20
    brne .Lcache_miss
    adiw r30,2
    add r30,r24
    adc r31,r1
    ld r24,Z
    and r24,r18
    breq .Lcache_empty
    ldi r24,1
    ret
.Lcache_empty:
    clr r24
    ret
.Lcache_miss:
    /* Four saved bytes only on a cache miss, none on the common hit path. */
    push r16
    push r17
    push r28
    push r29
    mov r16,r24
    mov r17,r18
    st Z+,r22
    st Z+,r23
    movw r28,r30
    lsl r22
    rol r23
    lsl r22
    rol r23
    lsl r22
    rol r23
    subi r23,hi8(-0x0c00)
    movw r20,r28
    ldi r18,8
    clr r19
    clr r24
    call SpiRamReadInto
    movw r30,r28
    add r30,r16
    adc r31,r1
    ld r24,Z
    and r24,r17
    breq .Lcache_miss_zero
    ldi r24,1
.Lcache_miss_zero:
    pop r29
    pop r28
    pop r17
    pop r16
    ret
.size World_CacheSolid,.-World_CacheSolid
.size World_ProbeSolid,.-World_ProbeSolid

.section .text.World_PhysicsSolidAt,"ax",@progbits
.global World_PhysicsSolidAt
.type World_PhysicsSolidAt,@function
World_PhysicsSolidAt:
    /* The loaded descriptor is the active level's width/height/wrap state.
     * Z retains the selected cache pointer through normalization. r27 selects
     * the four-entry physics cache (3) or the caller's single-entry probe (0).
     * Both entry points tail-jump to the same lookup core without a frame.
     */
    ldi r27,3
    lds r18,hudFrontPage
    ldi r19,1
    eor r18,r19
    ldi r19,57
    mul r18,r19
    movw r30,r0
    clr r1
    subi r30,lo8(-(hudVram+10))
    sbci r31,hi8(-(hudVram+10))
    rjmp .Lwrapped_normalize
.global World_ProbeSolidWrapped
.type World_ProbeSolidWrapped,@function
World_ProbeSolidWrapped:
    clr r27
    movw r30,r24
    movw r24,r22
    movw r22,r20
.Lwrapped_normalize:
    lds r26,loadChunk+4
    sbrs r26,0
    rjmp .Lwrapped_x_done
    lds r18,loadChunk
    lds r19,loadChunk+1
    cp r18,r1
    cpc r19,r1
    brne .Lwrapped_x_negative
    rjmp .Lwrapped_empty
.Lwrapped_x_negative:
    sbrs r25,7
    rjmp .Lwrapped_x_positive
    add r24,r18
    adc r25,r19
    rjmp .Lwrapped_x_negative
.Lwrapped_x_positive:
    cp r24,r18
    cpc r25,r19
    brlo .Lwrapped_x_done
    sub r24,r18
    sbc r25,r19
    rjmp .Lwrapped_x_positive
.Lwrapped_x_done:
    sbrs r26,1
    rjmp .Lwrapped_y_done
    lds r18,loadChunk+2
    lds r19,loadChunk+3
    cp r18,r1
    cpc r19,r1
    breq .Lwrapped_empty
.Lwrapped_y_negative:
    sbrs r23,7
    rjmp .Lwrapped_y_positive
    add r22,r18
    adc r23,r19
    rjmp .Lwrapped_y_negative
.Lwrapped_y_positive:
    cp r22,r18
    cpc r23,r19
    brlo .Lwrapped_y_done
    sub r22,r18
    sbc r23,r19
    rjmp .Lwrapped_y_positive
.Lwrapped_y_done:
    movw r20,r22
    movw r22,r24
    movw r24,r30
    jmp .Lcache_common
.Lwrapped_empty:
    clr r24
    ret
.size World_PhysicsSolidAt,.-World_PhysicsSolidAt
.size World_ProbeSolidWrapped,.-World_ProbeSolidWrapped

.section .text.World_PaintChangedTile,"ax",@progbits
.global World_PaintChangedTile
.type World_PaintChangedTile,@function
World_PaintChangedTile:
    /* tx=r24, ty=r22, changed=r21:20, color=r18, preserve=r16.
     * Exactly 12 saved bytes, no local stack array or frame allocation.
     * r9:8 changed; r11:10 visual address; r13:12 trigger address;
     * r14 repeated color nibble; r15 preserve; r16 row; r17 change mask;
     * Y points to four pixel bytes followed by two packed trigger bytes.
     */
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
    movw r8,r20
    andi r18,15
    mov r14,r18
    swap r18
    or r14,r18
    mov r15,r16
    /* visual = ty*2432 + tx*4. */
    ldi r18,128
    mul r22,r18
    movw r10,r0
    ldi r18,9
    mul r22,r18
    add r11,r0
    clr r1
    mov r18,r24
    clr r19
    lsl r18
    rol r19
    lsl r18
    rol r19
    add r10,r18
    adc r11,r19
    /* trigger = 0x82c0 + (ty*76+tx)*16. */
    ldi r18,76
    mul r22,r18
    movw r12,r0
    clr r1
    add r12,r24
    adc r13,r1
    ldi r18,4
.Lpaint_shift:
    lsl r12
    rol r13
    dec r18
    brne .Lpaint_shift
    ldi r18,lo8(0x82c0)
    add r12,r18
    ldi r18,hi8(0x82c0)
    adc r13,r18
    call HUD_BackScratch
    movw r28,r24
    adiw r28,34
    clr r16
.Lpaint_row:
    movw r30,r8
    add r30,r16
    adc r31,r1
    ld r17,Z
    tst r17
    breq .Lpaint_next
    ldi r24,1
    movw r22,r10
    movw r20,r28
    ldi r18,4
    clr r19
    call SpiRamReadInto
    tst r15
    breq .Lpaint_pixels
    clr r24
    movw r22,r12
    movw r20,r28
    subi r20,lo8(-4)
    sbci r21,hi8(-4)
    ldi r18,2
    clr r19
    call SpiRamReadInto
.Lpaint_pixels:
    movw r26,r28
    movw r30,r28
    adiw r30,4
    ldi r20,8
.Lpaint_pixel:
    cpi r20,8
    breq .Lpaint_trigger
    cpi r20,4
    brne .Lpaint_check
.Lpaint_trigger:
    ld r21,Z+
.Lpaint_check:
    lsl r17
    brcc .Lpaint_skip
    tst r15
    breq .Lpaint_apply
    mov r18,r21
    andi r18,0xc0
    brne .Lpaint_skip
.Lpaint_apply:
    ld r18,X
    mov r19,r14
    sbrc r20,0
    rjmp .Lpaint_low
    andi r18,0x0f
    andi r19,0xf0
    rjmp .Lpaint_store
.Lpaint_low:
    andi r18,0xf0
    andi r19,0x0f
.Lpaint_store:
    or r18,r19
    st X,r18
.Lpaint_skip:
    lsl r21
    lsl r21
    sbrc r20,0
    adiw r26,1
    dec r20
    brne .Lpaint_pixel
    ldi r24,1
    movw r22,r10
    movw r20,r28
    ldi r18,4
    clr r19
    call SpiRamWriteFrom
.Lpaint_next:
    ldi r18,lo8(304)
    add r10,r18
    ldi r18,hi8(304)
    adc r11,r18
    ldi r18,2
    add r12,r18
    adc r13,r1
    inc r16
    cpi r16,8
    breq .Lpaint_done
    rjmp .Lpaint_row
.Lpaint_done:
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
    ret
.size World_PaintChangedTile,.-World_PaintChangedTile

.section .text.World_ApplyMaskTile,"ax",@progbits
.global World_ApplyMaskTile
.type World_ApplyMaskTile,@function
World_ApplyMaskTile:
    /* solid=r25:24, flash rows=r23:22, signed dx=r20, signed dy=r18,
     * width=r16, height=r14, flags=r12, valid dimensions=r10.
     * No calls, saved registers, local stack or interrupt masking. The
     * callee-saved argument registers r10/r12/r14/r16 are read-only.
     */
    movw r26,r24
    clr r24
    clr r25
.Lmask_row:
    movw r30,r26
    adiw r30,16
    st Z,r1
    /* Tile clipping precedes the signed source-row projection. */
    mov r19,r10
    swap r19
    andi r19,15
    cp r25,r19
    brlo .Lmask_project
    rjmp .Lmask_next
.Lmask_project:
    mov r19,r25
    sub r19,r18
    cp r19,r14
    brlo .Lmask_load
    rjmp .Lmask_next
.Lmask_load:
    movw r30,r22
    add r30,r19
    adc r31,r1
    lpm r21,Z
    sbrc r12,0
    rjmp .Lmask_mirror
    /* Retain only the authored width's high bits. */
    ldi r19,255
    mov r0,r19
    ldi r19,8
    sub r19,r16
    rjmp .Lmask_width_test
.Lmask_width_shift:
    lsl r0
    dec r19
.Lmask_width_test:
    tst r19
    brne .Lmask_width_shift
    and r21,r0
    rjmp .Lmask_align
.Lmask_mirror:
    /* Reverse exactly width bits; ignored low source bits never enter. */
    mov r19,r16
    clr r0
.Lmask_reverse:
    lsl r21
    ror r0
    dec r19
    brne .Lmask_reverse
    mov r21,r0
.Lmask_align:
    mov r19,r20
    sbrc r19,7
    rjmp .Lmask_align_left
    rjmp .Lmask_right_test
.Lmask_right_shift:
    lsr r21
    dec r19
.Lmask_right_test:
    tst r19
    brne .Lmask_right_shift
    rjmp .Lmask_clip
.Lmask_align_left:
    neg r19
.Lmask_left_shift:
    lsl r21
    dec r19
    brne .Lmask_left_shift
.Lmask_clip:
    /* A level may end partway through the last resident tile. */
    mov r19,r10
    andi r19,15
    neg r19
    subi r19,-8
    ldi r31,255
    mov r0,r31
    rjmp .Lmask_clip_test
.Lmask_clip_shift:
    lsl r0
    dec r19
.Lmask_clip_test:
    tst r19
    brne .Lmask_clip_shift
    and r21,r0
    sbrc r12,1
    rjmp .Lmask_add
    /* Erasure reports steel only where the requested mask hits solid. */
    ld r19,X
    and r21,r19
    movw r30,r26
    adiw r30,8
    ld r0,Z
    mov r19,r21
    and r19,r0
    breq .Lmask_no_steel
    ori r24,128
.Lmask_no_steel:
    com r0
    and r21,r0
    ld r19,X
    eor r19,r21
    rjmp .Lmask_commit
.Lmask_add:
    ld r19,X
    mov r0,r19
    com r0
    and r21,r0
    or r19,r21
.Lmask_commit:
    st X,r19
    movw r30,r26
    adiw r30,16
    st Z,r21
    ldi r19,8
.Lmask_count:
    lsr r21
    brcc .Lmask_no_count
    inc r24
.Lmask_no_count:
    dec r19
    brne .Lmask_count
.Lmask_next:
    adiw r26,1
    inc r25
    cpi r25,8
    breq .Lmask_done
    rjmp .Lmask_row
.Lmask_done:
    ret
.size World_ApplyMaskTile,.-World_ApplyMaskTile

.section .text.World_TriggerAt,"ax",@progbits
.global World_TriggerAt
.type World_TriggerAt,@function
World_TriggerAt:
    /* x=r25:24, y=r23:22. loadChunk[4..7] is shared with the C occupancy
     * reader: flags/cache-high, group, occupancy byte, cache-low.
     * In-bounds empty tiles and exact hits need no stack. Misses save only
     * r14..r17; the two SPI reads use their final descriptor destinations.
     */
    lds r18,loadChunk
    lds r19,loadChunk+1
    cp r24,r18
    cpc r25,r19
    brlo .Ltrigger_x_ok
    rjmp .Ltrigger_zero
.Ltrigger_x_ok:
    lds r18,loadChunk+2
    lds r19,loadChunk+3
    cp r22,r18
    cpc r23,r19
    brlo .Ltrigger_y_ok
    rjmp .Ltrigger_zero
.Ltrigger_y_ok:
    mov r18,r24
    andi r18,7
    mov r19,r22
    andi r19,7
    lsr r25
    ror r24
    lsr r25
    ror r24
    lsr r25
    ror r24
    lsr r22
    lsr r22
    lsr r22
    ldi r20,76
    mul r22,r20
    movw r20,r0
    clr r1
    add r20,r24
    adc r21,r25
    /* Desired exact-cache low byte: y-row in 7..5, x-column in 4..2. */
    mov r24,r19
    swap r24
    lsl r24
    lsl r18
    lsl r18
    or r24,r18
    /* Descriptor cache bits: valid in bit 5, relative tile in bits 4..2. */
    mov r25,r20
    andi r25,7
    lsl r25
    lsl r25
    ori r25,0x20
    movw r22,r20
    lsr r23
    ror r22
    lsr r23
    ror r22
    lsr r23
    ror r22
    lds r18,loadChunk+5
    cp r22,r18
    brne .Ltrigger_slow
    lds r18,loadChunk+6
    mov r19,r20
    andi r19,7
    ldi r22,1
.Ltrigger_bit_test:
    tst r19
    breq .Ltrigger_bit_done
    lsl r22
    dec r19
    rjmp .Ltrigger_bit_test
.Ltrigger_bit_done:
    and r18,r22
    breq .Ltrigger_zero
    lds r18,loadChunk+4
    andi r18,0x3c
    cp r18,r25
    brne .Ltrigger_slow
    lds r18,loadChunk+7
    mov r19,r18
    andi r19,0xfc
    cp r19,r24
    brne .Ltrigger_slow
    mov r24,r18
    andi r24,3
    ret
.Ltrigger_zero:
    clr r24
    ret
.Ltrigger_slow:
    push r14
    push r15
    push r16
    push r17
    movw r14,r20
    mov r16,r24
    mov r17,r25
    /* The common path may have reused r22 for its occupancy bit mask. */
    movw r22,r14
    lsr r23
    ror r22
    lsr r23
    ror r22
    lsr r23
    ror r22
    lds r18,loadChunk+5
    cp r22,r18
    breq .Ltrigger_exact
    sts loadChunk+5,r22
    lds r18,loadChunk+4
    andi r18,0xc3
    sts loadChunk+4,r18
    sts loadChunk+7,r1
    subi r22,lo8(-0xf7e8)
    sbci r23,hi8(-0xf7e8)
    ldi r20,lo8(loadChunk+6)
    ldi r21,hi8(loadChunk+6)
    ldi r18,1
    clr r19
    ldi r24,1
    call SpiRamReadInto
    lds r18,loadChunk+6
    mov r19,r14
    andi r19,7
    ldi r22,1
.Ltrigger_new_bit:
    tst r19
    breq .Ltrigger_new_done
    lsl r22
    dec r19
    rjmp .Ltrigger_new_bit
.Ltrigger_new_done:
    and r18,r22
    brne .Ltrigger_exact
    clr r24
    rjmp .Ltrigger_return
.Ltrigger_exact:
    movw r22,r14
    ldi r18,4
.Ltrigger_addr_shift:
    lsl r22
    rol r23
    dec r18
    brne .Ltrigger_addr_shift
    /* cache-low >>4 supplies row*2 plus the packed-byte selector. */
    mov r18,r16
    swap r18
    andi r18,15
    add r22,r18
    adc r23,r1
    subi r22,lo8(-0x82c0)
    sbci r23,hi8(-0x82c0)
    ldi r20,lo8(loadChunk+7)
    ldi r21,hi8(loadChunk+7)
    ldi r18,1
    clr r19
    clr r24
    call SpiRamReadInto
    lds r24,loadChunk+7
    mov r18,r16
    lsr r18
    andi r18,6
    ldi r19,6
    sub r19,r18
.Ltrigger_decode_test:
    tst r19
    breq .Ltrigger_decoded
    lsr r24
    dec r19
    rjmp .Ltrigger_decode_test
.Ltrigger_decoded:
    andi r24,3
    or r16,r24
    sts loadChunk+7,r16
    lds r18,loadChunk+4
    andi r18,0xc3
    or r18,r17
    sts loadChunk+4,r18
.Ltrigger_return:
    pop r17
    pop r16
    pop r15
    pop r14
    ret
.size World_TriggerAt,.-World_TriggerAt
.section .text.World_BuildTriggerOccupancy,"ax",@progbits
.global World_BuildTriggerOccupancy
.type World_BuildTriggerOccupancy,@function
World_BuildTriggerOccupancy:
    /* Source r13:12, occupancy destination r15:14, output r16,
     * tile bit r17, accumulated hazards r28, tile occupancy r29.
     * No local frame. The loader owns the eight-byte loadChunk buffer. */
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    ldi r24,0xc0
    ldi r25,0x82
    movw r12,r24
    ldi r24,0xe8
    ldi r25,0xf7
    movw r14,r24
    clr r16
    ldi r17,1
    clr r28
.Loccup_tile:
    clr r29
.Loccup_half:
    clr r24
    movw r22,r12
    ldi r20,lo8(loadChunk)
    ldi r21,hi8(loadChunk)
    ldi r18,8
    clr r19
    call SpiRamReadInto
    ldi r30,lo8(loadChunk)
    ldi r31,hi8(loadChunk)
    ldi r18,8
/* Named boundaries allow exhaustive linked tests of the actual inner loop. */
.global World_OccupancyScanBegin
World_OccupancyScanBegin:
    ld r24,Z+
    or r29,r24
    mov r25,r24
    lsr r25
    eor r24,r25
    andi r24,0x55
    /* A two-bit lane is water/fire exactly when its two bits differ.
     * Exit lanes (11) and empty lanes (00) contribute nothing. */
    or r28,r24
    dec r18
    brne World_OccupancyScanBegin
.global World_OccupancyScanEnd
World_OccupancyScanEnd:
    movw r22,r12
    subi r22,lo8(-8)
    sbci r23,hi8(-8)
    movw r12,r22
    sbrc r12,3
    rjmp .Loccup_half
    tst r29
    breq .Loccup_empty
    or r16,r17
.Loccup_empty:
    lsl r17
    breq .Loccup_flush
    ldi r24,0x80
    cp r12,r24
    ldi r24,0xf9
    cpc r13,r24
    breq .Loccup_flush
    rjmp .Loccup_tile
.Loccup_flush:
    /* Restore byte zero after the timed writer, including the final half. */
    lds r29,loadChunk
    sts loadChunk,r16
    ldi r24,1
    movw r22,r14
    ldi r20,lo8(loadChunk)
    ldi r21,hi8(loadChunk)
    ldi r18,1
    clr r19
    call SpiRamWriteFrom
    sts loadChunk,r29
    movw r24,r14
    adiw r24,1
    movw r14,r24
    clr r16
    ldi r17,1
    ldi r24,0x80
    cp r12,r24
    ldi r24,0xf9
    cpc r13,r24
    breq .Loccup_done
    rjmp .Loccup_tile
.Loccup_done:
    clr r24
    tst r28
    breq .Loccup_return
    inc r24
.Loccup_return:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    ret
.size World_BuildTriggerOccupancy,.-World_BuildTriggerOccupancy

.section .text.World_HazardScanChunk,"ax",@progbits
.global World_HazardScanChunk
.type World_HazardScanChunk,@function
World_HazardScanChunk:
    /* ctx=r25:24, packed little-endian pair=r23:22, rx=r20,
     * n=r18, screen x=r16 (read-only). Valid rx 0..7; an occupied
     * chunk ends within the eight pixels, otherwise packed pair is zero.
     * Context offsets: out0,count16,addr18,used20,overflow21,type22,
     * start23,length24. Borrowed back HUD storage, no local stack frame. */
    tst r18
    brne .Lhazscan_enter
    ret
.Lhazscan_enter:
    push r10
    push r11
    push r12
    push r13
    push r28
    push r29
    movw r28,r24
    mov r10,r23
    mov r11,r22
    mov r12,r18
    mov r13,r16
    lsl r20
    rjmp .Lhazscan_shift_test
.Lhazscan_shift:
    lsl r10
    rol r11
    dec r20
.Lhazscan_shift_test:
    tst r20
    brne .Lhazscan_shift
.Lhazscan_pixel:
    mov r24,r11
    swap r24
    andi r24,12
    lsr r24
    lsr r24
    cpi r24,3
    brne .Lhazscan_type
    clr r24
.Lhazscan_type:
    ldd r25,Y+22
    cp r24,r25
    brne .Lhazscan_change
    tst r24
    breq .Lhazscan_next
    ldd r24,Y+24
    inc r24
    std Y+24,r24
    rjmp .Lhazscan_next
.Lhazscan_change:
    ldd r22,Y+23
    ldd r23,Y+24
    std Y+22,r24
    std Y+24,r1
    tst r24
    breq .Lhazscan_flush_old
    std Y+23,r13
    ldi r24,1
    std Y+24,r24
.Lhazscan_flush_old:
    tst r25
    breq .Lhazscan_next
    cpi r25,2
    brne .Lhazscan_record
    ori r22,128
.Lhazscan_record:
    ldd r24,Y+16
    ldd r25,Y+17
    ldi r18,1
    cpi r24,241
    cpc r25,r18
    brlo .Lhazscan_append
    std Y+21,r18
    rjmp .Lhazscan_next
.Lhazscan_append:
    adiw r24,1
    std Y+16,r24
    std Y+17,r25
    ldd r18,Y+20
    mov r19,r18
    lsl r19
    movw r30,r28
    add r30,r19
    adc r31,r1
    st Z+,r22
    st Z,r23
    inc r18
    std Y+20,r18
    cpi r18,8
    brne .Lhazscan_next
    ldi r24,1
    ldd r22,Y+18
    ldd r23,Y+19
    movw r20,r28
    ldi r18,16
    clr r19
    call SpiRamWriteFrom
    ldd r24,Y+18
    ldd r25,Y+19
    adiw r24,16
    std Y+18,r24
    std Y+19,r25
    std Y+20,r1
.Lhazscan_next:
    lsl r10
    rol r11
    lsl r10
    rol r11
    inc r13
    dec r12
    breq .Lhazscan_done
    rjmp .Lhazscan_pixel
.Lhazscan_done:
    pop r29
    pop r28
    pop r13
    pop r12
    pop r11
    pop r10
    ret
.size World_HazardScanChunk,.-World_HazardScanChunk

