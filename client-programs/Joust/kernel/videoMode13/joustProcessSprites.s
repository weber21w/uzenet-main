/* DIRECT: one streamed cell per call, with no persistent source list.
 * Legacy fixture path: foreground-only command iteration. Sprite ABI: x,y,tile,flags (4 bytes).
 * i aliases scratch[0]; scratch[1..4] holds admitted destination slots.
 * Each helper uses the regular AVR ABI. Keep cell/flags/offsets in saved
 * registers across calls; publish VRAM only after the pixel renderer returns.
 */
#if VRAM_TILES_H != 20
#error Joust command dispatcher requires twenty columns
#endif
.section .text.ProcessSprites,"ax",@progbits
#if JOUST_DIRECT_OBJECTS
.global JoustBlitCommand
.type JoustBlitCommand,@function
JoustBlitCommand:
#else
.global ProcessSprites
.type ProcessSprites,@function
ProcessSprites:
#endif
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
#if !JOUST_DIRECT_OBJECTS
    sts joust_native_blit_count,r1
    sts i,r1
.Lprocess_next:
    lds r18,i
    lds r19,joust_native_cell_count
    cp r18,r19
    brlo .Lprocess_command
    rjmp .Lprocess_done
.Lprocess_command:
    ldi r19,4
    mul r18,r19
    movw r30,r0
    clr r1
    subi r30,lo8(-(sprites))
    sbci r31,hi8(-(sprites))
#else
    ldi r30,lo8(joust_native_command)
    ldi r31,hi8(joust_native_command)
#endif
    ld r24,Z
    ldd r22,Z+1
    ldd r14,Z+2
    ldd r13,Z+3
    mov r19,r24
    andi r19,7
    mov r10,r19
    mov r19,r22
    andi r19,7
    mov r11,r19
    lsr r22
    lsr r22
    lsr r22
    ldi r19,20
    mul r22,r19
    movw r28,r0
    clr r1
    mov r19,r24
    lsr r19
    lsr r19
    lsr r19
    add r28,r19
    adc r29,r1
    cpi r24,248
    brlo .Lprocess_cell
    sbiw r28,32
.Lprocess_cell:
    movw r24,r28
    mov r22,r13
    ldi r20,lo8(joust_native_tile_scratch+1)
    ldi r21,hi8(joust_native_tile_scratch+1)
    call JoustAcquireSpriteSlots
    mov r9,r24
    sbrc r13,1
    rjmp .Lprocess_tint
    mov r24,r13
    mov r22,r14
    andi r22,63
    mov r20,r10
    mov r18,r11
    ldi r16,lo8(joust_native_tile_scratch+1)
    ldi r17,hi8(joust_native_tile_scratch+1)
    call JoustNormalCell
.Lprocess_commit:
    movw r24,r28
    mov r22,r9
    ldi r20,lo8(joust_native_tile_scratch+1)
    ldi r21,hi8(joust_native_tile_scratch+1)
    call JoustCommitSpriteSlots
    lds r18,i
    inc r18
    sts i,r18
#if JOUST_DIRECT_OBJECTS
    rjmp .Lprocess_done
#else
    rjmp .Lprocess_next
#endif
.Lprocess_tint:
    mov r19,r13
    swap r19
    lsr r19
    andi r19,6
    ldi r30,lo8(sprites_tile_banks)
    ldi r31,hi8(sprites_tile_banks)
    add r30,r19
    adc r31,r1
    ld r24,Z+
    ld r25,Z
    ldi r30,lo8(JoustNativeRowMaps)
    ldi r31,hi8(JoustNativeRowMaps)
    add r30,r19
    adc r31,r1
    lpm r22,Z+
    lpm r23,Z
    mov r19,r14
    andi r19,63
    ldi r20,8
    mul r19,r20
    add r22,r0
    adc r23,r1
    clr r1
    mov r19,r14
    swap r19
    lsr r19
    lsr r19
    andi r19,3
    ldi r30,lo8(.Lprocess_tints)
    ldi r31,hi8(.Lprocess_tints)
    add r30,r19
    adc r31,r1
    lpm r12,Z
    /* Only the three generated spawn-feet tiles sit behind opaque scenery.
     * Keep the selected flash ink in the low bits of the tint argument. */
    mov r19,r13
    andi r19,192
    cpi r19,64
    brne .Lprocess_tint_ready
    mov r19,r14
    andi r19,63
    subi r19,JOUST_SPAWN_FEET_FIRST
    cpi r19,3
    brsh .Lprocess_tint_ready
    ldi r19,128
    or r12,r19
.Lprocess_tint_ready:
    mov r20,r10
    mov r18,r11
    mov r16,r13
    andi r16,1
    ldi r17,lo8(joust_native_tile_scratch+1)
    mov r14,r17
    ldi r17,hi8(joust_native_tile_scratch+1)
    mov r15,r17
    call JoustTintCell
    rjmp .Lprocess_commit
.Lprocess_done:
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
    ret
#if JOUST_DIRECT_OBJECTS
.size JoustBlitCommand,.-JoustBlitCommand
#else
.size ProcessSprites,.-ProcessSprites
#endif
.section .progmem.data.JoustSpawnTints,"a",@progbits
.Lprocess_tints:
    .byte 0,12,3,13
