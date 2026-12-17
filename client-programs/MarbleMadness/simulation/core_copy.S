/* Fixed131-byte external simulation core. The C call site checks sizeof.
   Source and destination are distinct complete cores, or the same object.
   Preserve all callee-saved registers and r1; no SPI or persistent workspace. */
.section .text.MmWorldCoreCopy
.global MmWorldCoreCopy,mm_world_core_copy_bytes
.set mm_world_core_copy_bytes,131
.type MmWorldCoreCopy,@function
MmWorldCoreCopy:
    movw r26,r24
    movw r30,r22
    ldi r18,16
1:
.rept 8
    ld r0,Z+
    st X+,r0
.endr
    dec r18
    brne 1b
.rept 3
    ld r0,Z+
    st X+,r0
.endr
    ret
.size MmWorldCoreCopy,.-MmWorldCoreCopy
