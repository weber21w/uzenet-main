/* Joust destination-cell management, fixed 20-column Mode 13 grid.
 * ABI cell r25:r24, coverage flags/fresh bits r22, slots r21:r20.
 * Acquisition retains VRAM until pixels have been drawn; commit publishes only
 * newly allocated slots. CopyTileToRam is called with the standard AVR ABI.
 */
#if VRAM_TILES_H != 20
#error Joust destination helpers require twenty columns
#endif
.section .text.JoustAcquireSpriteSlots,"ax",@progbits
.global JoustAcquireSpriteSlots
.type JoustAcquireSpriteSlots,@function
JoustAcquireSpriteSlots:
    push r10
    push r11
    push r12
    push r13
    push r16
    push r17
    push r28
    push r29
    movw r16,r24
    subi r16,lo8(-(vram))
    sbci r17,hi8(-(vram))
    movw r28,r20
    mov r12,r22
    lsr r12
    lsr r12
    ldi r24,1
    mov r13,r24
    clr r10
.Lacquire_quadrant:
    ldi r19,255
    st Y,r19
    sbrs r12,0
    rjmp .Lacquire_next
    movw r30,r16
    ld r11,Z
    sbrs r11,7
    rjmp .Lacquire_existing
    lds r22,free_tile_index
#if JOUST_DIRECT_OBJECTS
    lds r19,joust_native_tile_limit
    cp r22,r19
#else
    cpi r22,RAM_TILES_COUNT
#endif
    brsh .Lacquire_next
    mov r24,r11
    subi r24,128
    mov r11,r22
    mov r19,r22
    inc r19
    sts free_tile_index,r19
    call CopyTileToRam
    or r10,r13
.Lacquire_existing:
    st Y,r11
    lds r19,joust_native_blit_count
    inc r19
    sts joust_native_blit_count,r19
.Lacquire_next:
    adiw r28,1
    lsr r12
    lsl r13
    mov r19,r13
    cpi r19,16
    breq .Lacquire_done
    ldi r19,1
    sbrc r13,2
    ldi r19,19
    add r16,r19
    adc r17,r1
    rjmp .Lacquire_quadrant
.Lacquire_done:
    mov r24,r10
    pop r29
    pop r28
    pop r17
    pop r16
    pop r13
    pop r12
    pop r11
    pop r10
    ret
.size JoustAcquireSpriteSlots,.-JoustAcquireSpriteSlots

.section .text.JoustCommitSpriteSlots,"ax",@progbits
.global JoustCommitSpriteSlots
.type JoustCommitSpriteSlots,@function
JoustCommitSpriteSlots:
    movw r30,r24
    subi r30,lo8(-(vram))
    sbci r31,hi8(-(vram))
    movw r26,r20
    ldi r18,4
.Lcommit_quadrant:
    ld r19,X+
    sbrc r22,0
    st Z,r19
    lsr r22
    dec r18
    breq .Lcommit_done
    adiw r30,1
    cpi r18,2
    brne .Lcommit_quadrant
    adiw r30,18
    rjmp .Lcommit_quadrant
.Lcommit_done:
    ret
.size JoustCommitSpriteSlots,.-JoustCommitSpriteSlots
