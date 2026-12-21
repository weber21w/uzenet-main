/* Shared raster/foreground service. Packed records: uint16 offset, uint8 tile.
 * Uses only C call-clobbered registers; r1 and all saved registers survive. */
.section .mbresident.restore,"ax",@progbits
.global RestoreBackground
.type RestoreBackground,@function
RestoreBackground:
 lds r18,free_tile_index
 tst r18
 breq 2f
 ldi r30,lo8(ram_tiles_restore)
 ldi r31,hi8(ram_tiles_restore)
 ldi r20,lo8(vram)
 ldi r21,hi8(vram)
1: ld r26,Z+
 ld r27,Z+
 ld r24,Z+
 add r26,r20
 adc r27,r21
 st X,r24
 dec r18
 brne 1b
2: ret
.size RestoreBackground,.-RestoreBackground
