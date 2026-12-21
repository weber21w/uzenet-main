/* Expand four room-index nibbles to DAC bytes and publish one LUT word.
 * C ABI: key r25:r24, physical LUT page r22, code r20. Also writes four
 * contiguous colors at FC_WORD_COLORS for the following SPI shadow write.
 * The exporter proves one room palette across all scenes. Read its aligned
 * flash table directly so overlays need no palette scratch initialization.
 */
#include "word-scratch.h"
.section .text.FullColorWordColors,"ax",@progbits
.global FullColorWordColors
.type FullColorWordColors,@function
FullColorWordColors:
    mov r18,r24
    mov r19,r25
    mov r26,r20
    mov r27,r22
    ldi r31,hi8(fc_word_room_palette)
.macro word_color source,high,offset
    mov r30,\source
    .if \high
    swap r30
    .endif
    andi r30,15
    ori r30,lo8(fc_word_room_palette)
    lpm r0,Z
    st X+,r0
    sts FC_WORD_COLORS+\offset,r0
.endm
    word_color r19,1,0
    word_color r19,0,1
    word_color r18,1,2
    word_color r18,0,3
    ret
.size FullColorWordColors,.-FullColorWordColors
