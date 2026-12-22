/* Native extended palette: exactly 226 entries in a page-aligned SRAM page.
 * The private C source checks the table length, extended mode and 15 colors;
 * the native linker checks page alignment. Bytes 226..255 hold game state.
 * Both routines are leaves, use caller-clobbered registers and preserve r1. */
.section .text.SetPalette,"ax",@progbits
.global SetPalette
.type SetPalette,@function
SetPalette:
    ldi r18,lo8(PaletteEncodingTable)
    ldi r19,hi8(PaletteEncodingTable)
    ldi r26,lo8(palette)
    ldi r27,hi8(palette)
.Lpalette_fill:
    movw r30,r18
    lpm r20,Z+
    movw r18,r30
    andi r20,15
    clr r21
    cp r20,r22
    brsh .Lpalette_store
    movw r30,r24
    add r30,r20
    adc r31,r1
    lpm r21,Z
.Lpalette_store:
    st X+,r21
    cpi r26,226
    brne .Lpalette_fill
    ret
.size SetPalette,.-SetPalette

.section .text.SetPaletteColor,"ax",@progbits
.global SetPaletteColor
.type SetPaletteColor,@function
SetPaletteColor:
    ldi r30,lo8(PaletteEncodingTable)
    ldi r31,hi8(PaletteEncodingTable)
    ldi r26,lo8(palette)
    ldi r27,hi8(palette)
.Lpalette_color:
    lpm r18,Z+
    andi r18,15
    cp r18,r24
    brne .Lpalette_next
    st X,r22
.Lpalette_next:
    inc r26
    cpi r26,226
    brne .Lpalette_color
    ret
.size SetPaletteColor,.-SetPaletteColor
