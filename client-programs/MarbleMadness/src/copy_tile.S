.section .text.MmDirectCopyTile,"ax",@progbits
.global MmDirectCopyTile
.type MmDirectCopyTile,@function
MmDirectCopyTile:
    movw r26,r24
    movw r30,r22
.rept 32
    lpm r0,Z+
    st X+,r0
.endr
    ret
.size MmDirectCopyTile,.-MmDirectCopyTile

/* Measured foreground reservation for the future simulation/audio frontend.
 * This burns cycles; it does not execute or qualify the campaign simulation. */
.section .text.MmDirectSimulationReserve,"ax",@progbits
.global MmDirectSimulationReserve
.type MmDirectSimulationReserve,@function
MmDirectSimulationReserve:
    ldi r24,lo8(12500)
    ldi r25,hi8(12500)
2:  sbiw r24,1
    brne 2b
    ret
.size MmDirectSimulationReserve,.-MmDirectSimulationReserve

/* Restore all25 linear tile rows. Seven-byte groups avoid the libc
 * per-byte16-bit count update; only caller-clobbered registers are used. */
.section .text.MmDirectCopyMap,"ax",@progbits
.global MmDirectCopyMap
MmDirectCopyMap:
    movw r30,r24
    ldi r26,lo8(vram)
    ldi r27,hi8(vram)
    ldi r18,100
1:
.rept 7
    lpm r0,Z+
    st X+,r0
.endr
    dec r18
    brne 1b
    ret
