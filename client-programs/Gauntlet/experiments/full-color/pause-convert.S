/* Convert a fully prepared GPS2 pause screen in place while display is black.
 * All number/player duplication writes must finish before this C-ABI call.
 * Map: old scattered rows -> 24x31 contiguous descriptors at 0x100, slots
 * (old descriptor-96)/4. Palette: 0x500..0x600 -> 0x400..0x500.
 * Tiles: each 160-byte row moves left from xx60 to xx00, preserving all40
 * slots. Copy map first, then palette, then tiles: no source is overwritten
 * before use, no staging allocation, no SPI/asset changes, no color changes.
 */
.section .text.FullColorPauseConvert,"ax",@progbits
.global FullColorPauseConvert
.type FullColorPauseConvert,@function
FullColorPauseConvert:
    push r28
    push r29
    ldi r20,lo8(fc_front_map_rows)
    ldi r21,hi8(fc_front_map_rows)
    ldi r26,0
    ldi r27,1
    ldi r24,24
1:  movw r30,r20
    lpm r28,Z+
    lpm r29,Z+
    movw r20,r30
    ldi r18,31
2:  ld r19,Y+
    subi r19,96
    lsr r19
    lsr r19
    st X+,r19
    dec r18
    brne 2b
    dec r24
    brne 1b
    ldi r30,0
    ldi r31,5
    ldi r26,0
    ldi r27,4
    /* Copy the 256-byte page with a byte counter, then its final guard.
     * Same code size; avoids a word decrement on every palette byte. */
    ldi r18,0
3:  ld r20,Z+
    st X+,r20
    dec r18
    brne 3b
    ld r20,Z+
    st X+,r20
    ldi r31,6
    ldi r27,6
    ldi r24,8
4:  ldi r30,96
    clr r26
    ldi r18,160
5:  ld r19,Z+
    st X+,r19
    dec r18
    brne 5b
    inc r27
    dec r24
    brne 4b
    pop r29
    pop r28
    ret
.size FullColorPauseConvert,.-FullColorPauseConvert
