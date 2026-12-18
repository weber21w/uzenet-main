/* Build a native SPI background directly from native-produced source NT/CHR.
 * r24=source PPUCTRL, r22=effective PPUMASK. Return status0, preserve r2-r17/Y.
 * Caller blanks scanout, commits source working state and owns the SPI bus.
 * This overwrites BG palette pages with NT scratch and the first 48 RAM-tile
 * bytes with conversion scratch. Bind palettes and compose sprites afterwards.
 * Original 2bpp colors/attributes are preserved. No captured screen, room image,
 * source-opcode dispatch or runtime program-flash writes are involved.
 */
#include "ppu_config.h"
#include "stream_config.h"
#include "../data/stream/config.inc"
.section .progmem.spy_stream_pairs,"a",@progbits
spy_stream_pair_encode: .incbin "../data/stream/packed-pair-encode.bin"
.section .text.spy_stream_background,"ax",@progbits
.global spy_stream_background
spy_stream_background:
    .irp n,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,28,29
    push r\n
    .endr
    mov r16,r24
    mov r17,r22
    /* The source's vertical mirroring selects one of two physical NTs. */
    ldi r24,hh8(SPY_PPU_NAMETABLES)
    ldi r22,lo8(SPY_PPU_NAMETABLES)
    ldi r23,hi8(SPY_PPU_NAMETABLES)
    sbrc r16,0
    subi r23,lo8(-4)
    ldi r20,lo8(spy_stream_bg_palettes)
    ldi r21,hi8(spy_stream_bg_palettes)
    clr r18
    ldi r19,4
    call SpiRamReadInto
    ldi r18,lo8(SPY_STREAM_CHR_OFFSET)
    mov r4,r18
    ldi r18,hi8(SPY_STREAM_CHR_OFFSET)
    sbrc r16,4
    subi r18,lo8(-0x20)
    mov r5,r18
    ldi r18,lo8(SPY_STREAM_BASE)
    mov r2,r18
    ldi r18,hi8(SPY_STREAM_BASE)
    mov r3,r18
    clr r8
    clr r9
    clr r10
    clr r12
    clr r13
    clr r14
    clr r15
    ldi r28,lo8(spy_stream_cells)
    ldi r29,hi8(spy_stream_cells)
.Lcell:
    ldi r26,lo8(spy_stream_bg_palettes)
    ldi r27,hi8(spy_stream_bg_palettes)
    add r26,r12
    adc r27,r13
    ld r24,X
    sbrs r17,3
    rjmp .Lblank_tile
    tst r14
    brne .Lread_tile
    sbrs r17,1
    rjmp .Lblank_tile
.Lread_tile:
    ldi r18,32
    mul r24,r18
    movw r22,r0
    clr r1
    add r22,r4
    adc r23,r5
    clr r24
    ldi r20,lo8(ram_tiles)
    ldi r21,hi8(ram_tiles)
    ldi r18,32
    clr r19
    call SpiRamReadInto
    rjmp .Ltile_ready
.Lblank_tile:
    ldi r26,lo8(ram_tiles)
    ldi r27,hi8(ram_tiles)
    ldi r18,32
.Lzero_tile:
    st X+,r1
    dec r18
    brne .Lzero_tile
.Ltile_ready:
    /* Extract the original attribute quadrant for this cell. */
    mov r18,r15
    lsr r18
    lsr r18
    lsl r18
    lsl r18
    lsl r18
    mov r19,r14
    lsr r19
    lsr r19
    add r18,r19
    ldi r26,lo8(spy_stream_bg_palettes+960)
    ldi r27,hi8(spy_stream_bg_palettes+960)
    add r26,r18
    adc r27,r1
    ld r24,X
    mov r18,r15
    andi r18,2
    mov r19,r14
    andi r19,2
    lsr r19
    or r18,r19
    lsl r18
    breq .Lattribute_ready
.Lattribute_shift:
    lsr r24
    dec r18
    brne .Lattribute_shift
.Lattribute_ready:
    andi r24,3
    subi r24,lo8(-56)
    /* Pack the 6-bit BG symbol into the live cell metadata. */
    mov r18,r24
    clr r19
    mov r20,r10
    tst r20
    breq .Lsymbol_shifted
.Lsymbol_shift:
    lsl r18
    rol r19
    dec r20
    brne .Lsymbol_shift
.Lsymbol_shifted:
    or r8,r18
    or r9,r19
    ldi r18,6
    add r10,r18
    ldi r18,8
    cp r10,r18
    brlo .Lsymbol_ready
    st Y+,r8
    mov r8,r9
    clr r9
    sub r10,r18
.Lsymbol_ready:
    /* Cached original 4bpp nibbles contain two unmodified 2bpp pixels.
     * Encode two adjacent pairs into one streamed byte (four pixels). */
    push r28
    push r29
    ldi r26,lo8(ram_tiles)
    ldi r27,hi8(ram_tiles)
    ldi r28,lo8(ram_tiles+32)
    ldi r29,hi8(ram_tiles+32)
    ldi r18,16
    mov r11,r18
.Lconvert:
    ld r18,X+
    ldi r30,lo8(spy_stream_pair_encode)
    ldi r31,hi8(spy_stream_pair_encode)
    add r30,r18
    adc r31,r1
    lpm r24,Z
    ld r18,X+
    ldi r30,lo8(spy_stream_pair_encode)
    ldi r31,hi8(spy_stream_pair_encode)
    add r30,r18
    adc r31,r1
    lpm r25,Z
    swap r25
    or r24,r25
    st Y+,r24
    dec r11
    brne .Lconvert
    pop r29
    pop r28
    movw r6,r2
    ldi r18,8
    mov r11,r18
.Lwrite_row:
    ldi r24,hh8(SPY_STREAM_BASE)
    movw r22,r6
    ldi r20,lo8(ram_tiles+48)
    mov r18,r11
    lsl r18
    sub r20,r18
    ldi r21,hi8(ram_tiles+32)
    ldi r18,2
    clr r19
    call SpiRamWriteFrom
    ldi r18,SPY_STREAM_STRIDE
    add r6,r18
    adc r7,r1
    dec r11
    brne .Lwrite_row
    ldi r18,1
    add r12,r18
    adc r13,r1
    ldi r18,2
    add r2,r18
    adc r3,r1
    inc r14
    ldi r18,32
    cp r14,r18
    breq .Lrow_done
    rjmp .Lcell
.Lrow_done:
    movw r6,r2
    ldi r18,8
    mov r11,r18
.Lpadding:
    ldi r24,hh8(SPY_STREAM_BASE)
    movw r22,r6
    ldi r20,0xe7
    call SpiRamWriteU8
    ldi r18,SPY_STREAM_STRIDE
    add r6,r18
    adc r7,r1
    dec r11
    brne .Lpadding
    /* 8 scanlines * 65 bytes, less the 64 bytes advanced across this row. */
    ldi r18,lo8(8*SPY_STREAM_STRIDE-64)
    add r2,r18
    ldi r18,hi8(8*SPY_STREAM_STRIDE-64)
    adc r3,r18
    clr r14
    inc r15
    ldi r18,30
    cp r15,r18
    breq .Ldone
    rjmp .Lcell
.Ldone:
    clr r24
    clr r1
    .irp n,29,28,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2
    pop r\n
    .endr
    ret
