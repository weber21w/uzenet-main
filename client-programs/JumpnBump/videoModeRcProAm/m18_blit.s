/* Foreground preparation, not the scanline interrupt. AVR-GCC ABI:
 * dst=r25:24, flash source=r23:22, flash palette=r21:20,
 * walking mask=r19:18, count=r16 (1..8). Return updated mask in r25:24.
 * Only call-clobbered registers are changed; r1 and r16 are preserved.
 * Transparent pixels do not read source/palette or overwrite scenery.
 */
#include <avr/io.h>
#ifndef M18_PACKED_SOURCE_ROWS
#define M18_PACKED_SOURCE_ROWS 0
#endif
#if M18_PACKED_SOURCE_ROWS
.global M18PackedSourceRows
.set M18PackedSourceRows,1
#endif
#ifndef M18_ALIGNED_MATERIAL_PALETTES
#define M18_ALIGNED_MATERIAL_PALETTES 0
#endif
#ifndef M18_BYTE_STEP_RAM_ROWS
#define M18_BYTE_STEP_RAM_ROWS 0
#endif
#ifndef M18_BYTE_STEP_SOURCE_ROWS
#define M18_BYTE_STEP_SOURCE_ROWS 0
#endif
#if M18_BYTE_STEP_SOURCE_ROWS
.global M18ByteStepSourceRows
.set M18ByteStepSourceRows,1
#endif
#if M18_BYTE_STEP_RAM_ROWS
.global M18ByteStepRamRows
.set M18ByteStepRamRows,1
#endif
#if M18_ALIGNED_MATERIAL_PALETTES
.global M18AlignedMaterialPalettes
.set M18AlignedMaterialPalettes,1
#endif
.macro MATERIAL_SPAN name, reverse
.section .text.\name,"ax",@progbits
.global \name
.type \name,@function
\name:
    movw r26,r24
    mov r24,r16
1:
 .if \reverse
    sbrs r18,0
 .else
    sbrs r19,7
 .endif
    rjmp 2f
    movw r30,r22
    lpm r0,Z
    movw r30,r20
    add r30,r0
    adc r31,r1
    lpm r0,Z
    st X,r0
2:
    adiw r26,1
 .if \reverse
    subi r22,1
    sbci r23,0
    lsr r19
    ror r18
 .else
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    lsl r18
    rol r19
 .endif
    dec r24
    brne 1b
    movw r24,r18
    ret
.size \name,.-\name
.endm
MATERIAL_SPAN M18BlitMaterialForward,0
MATERIAL_SPAN M18BlitMaterialReverse,1

/* Whole material row across up to three RAM tiles. Source and bits are already
 * clipped/aligned by the caller. src=24, palette=22, bits=20, tile map=18,
 * offset within first tile=16, count/flip=14:15. Count 1..16, offset 0..63.
 * Each map byte is a RAM tile 0..35 or 255 (discard). Caller guarantees the
 * clipped row's map entries exist. With M18_BYTE_STEP_SOURCE_ROWS, the source
 * is a clipped part of one aligned 16-byte row, traversed only inside it.
 * No SPI, new state, or interrupt masking. */
.section .text.M18BlitMaterialRow,"ax",@progbits
.global M18BlitMaterialRow
.type M18BlitMaterialRow,@function
M18BlitMaterialRow:
    push r14
    push r15
    call M18BlitMaterialRowScratchMask
    pop r15
    pop r14
    ret
.size M18BlitMaterialRow,.-M18BlitMaterialRow

/* Private strip entry: count/flip argument registers r14:r15 are dead in
 * the caller after this row. Preserve every other callee-saved register.
 * The public entry above retains the complete AVR-GCC calling contract. */
.global M18BlitMaterialRowScratchMask
.hidden M18BlitMaterialRowScratchMask
.type M18BlitMaterialRowScratchMask,@function
M18BlitMaterialRowScratchMask:
 .irp reg,r16,r17,r28,r29
    push \reg
 .endr
    movw r28,r18
    movw r18,r20
    movw r20,r22
    movw r22,r24
.Lmaterial_tile:
    ldi r17,8
    mov r24,r16
    andi r24,7
    sub r17,r24
    cp r14,r17
    brsh .Lmaterial_size
    mov r17,r14
.Lmaterial_size:
    ld r24,Y+
    cpi r24,255
    brne .Lmaterial_allocated
    rjmp .Lmaterial_discard
.Lmaterial_allocated:
    ldi r25,64
    mul r24,r25
    movw r26,r0
    clr r1
    add r26,r16
    adc r27,r1
    subi r26,lo8(-(rcproam_vm_ram_tiles))
    sbci r27,hi8(-(rcproam_vm_ram_tiles))
    mov r24,r17
    tst r15
    breq .Lmaterial_forward
    rjmp .Lmaterial_reverse
    /* Each segment has 1..8 pixels. Dispatch into the suffix of eight
     * identical pixel steps instead of spending DEC/BRNE on every pixel.
     * Jump tables contain actual one-word RJMPs, indexed in word addresses.
     * No MUL, extra stack, SPI, or changes to the ABI zero register. */
.macro MATERIAL_PIXEL reverse
 .if \reverse
    sbrs r18,0
 .else
    sbrs r19,7
 .endif
    rjmp 1f
    movw r30,r22
#if M18_PACKED_SOURCE_ROWS
    /* Descriptor = twice the physical base + byte-per-pixel offset.
     * One shift recovers the packed address; bit zero selects the nibble. */
    lsr r31
    ror r30
    lpm r25,Z
    sbrc r22,0
    swap r25
    andi r25,15
#else
    lpm r0,Z
#endif
    movw r30,r20
#if M18_ALIGNED_MATERIAL_PALETTES
    /* Checked game contract: palette aligned to 16, material ID <16. */
#if M18_PACKED_SOURCE_ROWS
    or r30,r25
#else
    or r30,r0
#endif
#else
#if M18_PACKED_SOURCE_ROWS
    add r30,r25
#else
    add r30,r0
#endif
    adc r31,r1
#endif
    lpm r0,Z
    st X,r0
1:
#if M18_BYTE_STEP_RAM_ROWS
    /* RAM base and each row start align to eight. A segment ends at or
     * before its row boundary; low-byte wrap can occur only after its final
     * pixel. X is reconstructed for the next segment before any access. */
    inc r26
#else
    adiw r26,1
#endif
 .if \reverse
#if M18_BYTE_STEP_SOURCE_ROWS
    /* The 16-byte flash source row cannot cross a page. Its terminal
     * decrement may wrap after the last pixel; the next row reloads it. */
    dec r22
#else
    subi r22,1
    sbci r23,0
#endif
    lsr r19
    ror r18
 .else
#if M18_BYTE_STEP_SOURCE_ROWS
    inc r22
#else
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
#endif
    lsl r18
    rol r19
 .endif
.endm
.macro MATERIAL_UNROLLED name,reverse
\name:
    ldi r30,lo8(pm(\name\()_table))
    ldi r31,hi8(pm(\name\()_table))
    add r30,r24
    adc r31,r1
    ijmp
\name\()_table:
    rjmp \name\()_end
 .irp n,1,2,3,4,5,6,7,8
    rjmp \name\()_pixel\n
 .endr
 .irp n,8,7,6,5,4,3,2,1
\name\()_pixel\n:
    MATERIAL_PIXEL \reverse
 .endr
\name\()_end:
    rjmp .Lmaterial_next
.endm
MATERIAL_UNROLLED .Lmaterial_forward,0
MATERIAL_UNROLLED .Lmaterial_reverse,1
.Lmaterial_discard:
    mov r24,r17
    tst r15
    brne .Lmaterial_discard_reverse
.Lmaterial_discard_forward:
#if M18_BYTE_STEP_SOURCE_ROWS
    inc r22
#else
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
#endif
    lsl r18
    rol r19
    dec r24
    brne .Lmaterial_discard_forward
    rjmp .Lmaterial_next
.Lmaterial_discard_reverse:
#if M18_BYTE_STEP_SOURCE_ROWS
    dec r22
#else
    subi r22,1
    sbci r23,0
#endif
    lsr r19
    ror r18
    dec r24
    brne .Lmaterial_discard_reverse
.Lmaterial_next:
    sub r14,r17
    breq .Lmaterial_done
    andi r16,248
    rjmp .Lmaterial_tile
.Lmaterial_done:
 .irp reg,r29,r28,r17,r16
    pop \reg
 .endr
    ret
.size M18BlitMaterialRowScratchMask,.-M18BlitMaterialRowScratchMask
