/* Fast Mode 13 VRAM background-index restoration.
 *
 * ram_tiles_restore entries are packed as:
 *   byte 0: VRAM address low
 *   byte 1: VRAM address high
 *   byte 2: original ROM tile index
 *
 * Uses only AVR-GCC call-clobbered registers and no stack/SRAM scratch.
 */
    .section .text.RestoreBackground,"ax",@progbits
    .global RestoreBackground
    .type RestoreBackground, @function

RestoreBackground:
    lds  r24, free_tile_index
    tst  r24
    breq .L_restore_done
    ldi  r30, lo8(ram_tiles_restore)
    ldi  r31, hi8(ram_tiles_restore)
.L_restore_loop:
    ld   r26, Z+
    ld   r27, Z+
    ld   r0, Z+
    st   X, r0
    dec  r24
    brne .L_restore_loop
.L_restore_done:
    ret

    .size RestoreBackground, .-RestoreBackground
