/* AVR-GCC ABI: address=r25:r24, cell=r25:r24 or native tile=r24.
 * Native32x32 map rotates into28x36 VRAM. Call-clobbered registers only;
 * no SRAM scratch or callee-save frame. Invalid addresses return0xffff.
 */
.section .text.ArcadeScreenCell,"ax",@progbits
.global ArcadeScreenCell
.type ArcadeScreenCell,@function
ArcadeScreenCell:
    subi r25,128
    cpi r25,4
    brsh .L_native_invalid
    mov r18,r24
    swap r18
    lsr r18
    andi r18,7
    swap r25
    lsr r25
    or r18,r25
    andi r24,31
    mov r19,r18
    subi r19,2
    cpi r19,28
    brsh .L_native_hud
    ldi r19,29
    sub r19,r18
    subi r24,lo8(-2)
    rjmp .L_native_cell
.L_native_hud:
    mov r19,r24
    subi r19,2
    cpi r19,28
    brsh .L_native_invalid
    ldi r19,29
    sub r19,r24
    /* Outer columns0,1,30,31 become rows34,35,0,1. */
    subi r18,lo8(-34)
    andi r18,63
    mov r24,r18
.L_native_cell:
    ldi r18,28
    mul r24,r18
    add r0,r19
    clr r25
    adc r1,r25
    movw r24,r0
    clr r1
    ret
.L_native_invalid:
    ldi r24,255
    ldi r25,255
    ret
.size ArcadeScreenCell,.-ArcadeScreenCell

.section .text.ArcadeReadTile,"ax",@progbits
.global ArcadeReadTile
.type ArcadeReadTile,@function
ArcadeReadTile:
    /* Inline the common mapping so terrain probes need no helper call. */
    subi r25,128
    cpi r25,4
    brsh .L_native_blank
    mov r18,r24
    swap r18
    lsr r18
    andi r18,7
    swap r25
    lsr r25
    or r18,r25
    andi r24,31
    mov r19,r18
    subi r19,2
    cpi r19,28
    brsh .L_read_outer
    ldi r19,29
    sub r19,r18
    subi r24,lo8(-2)
    rjmp .L_read_cell
.L_read_outer:
    /* Native outer columns30/31 are obsolete top HUD pointer storage. */
    cpi r18,30
    brsh .L_native_blank
    mov r19,r24
    subi r19,2
    cpi r19,28
    brsh .L_native_blank
    ldi r19,29
    sub r19,r24
    ldi r24,34
    add r24,r18
.L_read_cell:
    ldi r18,28
    mul r24,r18
    add r0,r19
    clr r25
    adc r1,r25
    movw r30,r0
    clr r1
    subi r30,lo8(-(vram))
    sbci r31,hi8(-(vram))
    ld r24,Z
    andi r24,127
    ldi r30,lo8(arcade_tile_codes)
    ldi r31,hi8(arcade_tile_codes)
    add r30,r24
    adc r31,r1
    lpm r24,Z
    ret
.L_native_blank:
    ldi r24,12
    ret
.size ArcadeReadTile,.-ArcadeReadTile
