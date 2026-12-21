/* 160-pixel, RAM-resident 4bpp scanout. VRAM entries MUST be RAM tile IDs.
 * Five-cycle LUT output + four-cycle fetch slot = nine cycles per pixel.
 * X addresses the 512-byte palette LUT; Z remains the tile data pointer.
 * Last two slots latch halves only after their current pixels are emitted.
 */
.macro VM14_OUT4 page, src
    mov XL, \src
    ldi XH, hi8(vm14_lut_ram + \page)
    ld r16, X
    out VIDEO, r16
.endm

.macro VM14_DRAW4_NEXT
    VM14_OUT4 0x000, r10
    ld r21, Y+
    nop
    nop
    VM14_OUT4 0x100, r10
    mul r21, r17
    nop
    nop
    VM14_OUT4 0x000, r11
    nop
    nop
    nop
    nop
    VM14_OUT4 0x100, r11
    movw ZL, r4
    add ZL, r0
    adc ZH, r1
    nop
    VM14_OUT4 0x000, r12
    ld r18, Z+
    nop
    nop
    VM14_OUT4 0x100, r12
    ld r19, Z+
    nop
    nop
    VM14_OUT4 0x000, r13
    ld r20, Z+
    movw r10, r18
    nop
    VM14_OUT4 0x100, r13
    ld r21, Z
    movw r12, r20
    nop
.endm

render_tile_line_2bpp:
    ldi r17, VM14_TILE_BYTES
    ld r21, Y+
    mul r21, r17
    movw ZL, r4
    add ZL, r0
    adc ZH, r1
    ld r10, Z+
    ld r11, Z+
    ld r12, Z+
    ld r13, Z
    .rept (SCREEN_TILES_H - 1)
    VM14_DRAW4_NEXT
    .endr
    .irp src, r10,r11,r12
    VM14_OUT4 0x000, \src
    nop
    nop
    nop
    nop
    VM14_OUT4 0x100, \src
    nop
    nop
    nop
    nop
    .endr
    VM14_OUT4 0x000, r13
    nop
    nop
    nop
    nop
    VM14_OUT4 0x100, r13
    VM14_CLOSE_SCANLINE_BLACK
    clr r1
    ret
