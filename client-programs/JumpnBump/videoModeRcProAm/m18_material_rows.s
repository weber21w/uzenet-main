/* Whole clipped strip of a standard 16x16 material sprite. AVR ABI:
 * descriptor=24, display source y=22, rows=20, destination offset=18,
 * clipped source x=16, column-map start=14:15, clipped pixel count=12.
 * Caller validates dimensions, nonnull pixels/mask/palette, pixel stride
 * 0/16, mask stride 0/2, and clips geometry to the visible strip.
 * All source data/palette are flash. Only the foreground helper uses SPI.
 * No interrupt masking or runtime state. r1 remains zero at call boundaries.
 */
#include "m18_material_frame.inc"
.section .text.M18CompositeMaterialRows,"ax",@progbits
.global M18CompositeMaterialRows
.type M18CompositeMaterialRows,@function
M18CompositeMaterialRows:
    M18_SAVE_MATERIAL_FRAME
/* Private tail entry: caller has saved the frame above, including the
 * original callee-saved argument registers. Return directly to its caller. */
.global M18CompositeMaterialRowsSaved
.hidden M18CompositeMaterialRowsSaved
M18CompositeMaterialRowsSaved:
    mov r17,r12             /* clipped pixel count */
    mov r12,r16             /* clipped display source x */
    mov r16,r18             /* first destination offset */
    mov r13,r20             /* rows remaining */
    movw r8,r14             /* column-map start survives row-blitter args */
    movw r28,r24
    ldd r10,Y+2
    ldd r11,Y+3
    add r10,r22
    adc r11,r1
    lds r24,rcproam_vm+10
    lds r25,rcproam_vm+11
    add r10,r24
    adc r11,r25            /* arena/world y of first visible row */
    ldd r18,Y+14
    sbrs r18,1
    rjmp .Lrows_source_y
    ldi r24,15
    sub r24,r22
    mov r22,r24
.Lrows_source_y:
    ldd r2,Y+8
    ldd r3,Y+9
    ldd r4,Y+10
    ldd r5,Y+11
    mov r24,r22
    clr r25
    lsl r24
    add r4,r24
    adc r5,r25             /* mask + source_y*2 */
    .rept 3
        lsl r24
        rol r25
    .endr
    add r2,r24
    adc r3,r25             /* pixels + source_y*16 */
    mov r24,r12
    sbrs r18,0
    rjmp .Lrows_source_x
    ldi r24,15
    sub r24,r12
.Lrows_source_x:
    add r2,r24
    adc r3,r1
    /* World X is invariant for this strip. Reloading the palette at the
     * blit costs less than rebuilding world X for every nonempty row. */
    ld r6,Y
    ldd r7,Y+1
    add r6,r12
    adc r7,r1
    lds r24,rcproam_vm+8
    lds r25,rcproam_vm+9
    add r6,r24
    adc r7,r25
    /* Valid AVR SRAM addresses use only the low five bits of r9. Bit 7
     * caches foreground presence; remove it when passing the row map. */
    lds r24,rcproam_vm
    lds r25,rcproam_vm+1
    or r24,r25
    lds r25,rcproam_vm+3
    or r24,r25
    brne .Lrows_check_presence
    lds r24,rcproam_vm+2
    cpi r24,1
    breq .Lrows_next
.Lrows_check_presence:
    movw r24,r6
    movw r22,r10
    mov r20,r13
    call JnbForegroundStripPresent
    tst r24
    breq .Lrows_next
    mov r24,r9
    ori r24,128
    mov r9,r24
.Lrows_next:
    movw r30,r4
    lpm r15,Z+
    lpm r14,Z
    mov r24,r14
    or r24,r15
    breq .Lrows_advance
    ldd r18,Y+14
    mov r24,r12
    tst r24
    breq .Lrows_mask_ready
    sbrc r18,0
    rjmp .Lrows_shift_reverse
.Lrows_shift_forward:
    lsl r14
    rol r15
    dec r24
    brne .Lrows_shift_forward
    rjmp .Lrows_mask_ready
.Lrows_shift_reverse:
    lsr r15
    ror r14
    dec r24
    brne .Lrows_shift_reverse
.Lrows_mask_ready:
    sbrs r9,7
    rjmp .Lrows_blit
.Lrows_foreground:
    movw r24,r6
    movw r22,r10
    mov r20,r18
    andi r20,1
    call JnbForegroundVisibleKnown
    and r14,r24
    and r15,r25
    mov r24,r14
    or r24,r15
    breq .Lrows_advance
.Lrows_blit:
    movw r20,r14
    ldd r22,Y+12
    ldd r23,Y+13
    movw r18,r8
    andi r19,31
    mov r14,r17
    /* ANDI only accepts upper registers. */
    ldd r25,Y+14
    andi r25,1
    mov r15,r25
    movw r24,r2
    /* r14:r15 contain this row's consumed count/flip arguments. The next
     * iteration reloads its mask, so the private entry may clobber them. */
    call M18BlitMaterialRowScratchMask
.Lrows_advance:
    ldd r24,Y+14
    sbrc r24,1
    rjmp .Lrows_advance_reverse
    ldi r24,16
    add r2,r24
    adc r3,r1
    ldi r24,2
    add r4,r24
    adc r5,r1
    rjmp .Lrows_advanced
.Lrows_advance_reverse:
    ldi r24,16
    sub r2,r24
    sbc r3,r1
    ldi r24,2
    sub r4,r24
    sbc r5,r1
.Lrows_advanced:
    ldi r24,8
    add r16,r24
    ldi r24,1
    add r10,r24
    adc r11,r1
    dec r13
    breq .Lrows_done
    rjmp .Lrows_next
.Lrows_done:
    M18_RESTORE_MATERIAL_FRAME
    ret
.size M18CompositeMaterialRows,.-M18CompositeMaterialRows

/* x24, y22, rows20 (1..8). Conservative strip presence; no SPI access.
 * Metadata covers 32x8 cells and the right neighbor. A strip touches at
 * most two vertical cells. Boundary/wrapping cases use the safe row path.
 * Return zero only when all its rows are certainly clear of foreground. */
.section .text.JnbForegroundStripPresent,"ax",@progbits
.global JnbForegroundStripPresent
.type JnbForegroundStripPresent,@function
JnbForegroundStripPresent:
    ldi r18,hi8(352)
    cpi r24,lo8(352)
    cpc r25,r18
    brsh .Lstrip_presence_fallback
    tst r23
    brne .Lstrip_presence_fallback
    cpi r22,249
    brsh .Lstrip_presence_fallback
    movw r18,r24
    .rept 5
        lsr r19
        ror r18
    .endr
    mov r21,r22
    .rept 3
        lsr r21
    .endr
    ldi r19,11
    mul r21,r19
    movw r30,r0
    clr r1
    add r30,r18
    adc r31,r1
    subi r30,lo8(-(jnb_foreground_presence))
    sbci r31,hi8(-(jnb_foreground_presence))
    lpm r24,Z
    add r22,r20
    dec r22
    .rept 3
        lsr r22
    .endr
    cp r22,r21
    breq .Lstrip_presence_done
    adiw r30,11
    lpm r18,Z
    or r24,r18
.Lstrip_presence_done:
    ret
.Lstrip_presence_fallback:
    ldi r24,1
    ret
.size JnbForegroundStripPresent,.-JnbForegroundStripPresent
