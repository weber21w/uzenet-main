/* Lossless title decoder; called only when the retained logo is invalid. */
#include "joust_title_decoder_defs.h"
.section .text.JoustDecodeTitle,"ax",@progbits
.global JoustDecodeTitle
.type JoustDecodeTitle,@function
JoustDecodeTitle:
 ldi r26,lo8(ram_tiles)
 ldi r27,hi8(ram_tiles)
 ldi r24,lo8(TitleBits+TITLE_HUFFMAN_TREE_BYTES)
 ldi r25,hi8(TitleBits+TITLE_HUFFMAN_TREE_BYTES)
 ldi r22,lo8(1440)
 ldi r23,hi8(1440)
 clr r21
.Ltitle_pixel:
 clr r20
.Ltitle_node:
 tst r21
 brne .Ltitle_bit
 movw r30,r24
 lpm r18,Z+
 movw r24,r30
 cpi r24,lo8(TitleBits+376)
 ldi r19,hi8(TitleBits+376)
 cpc r25,r19
 brne .Ltitle_refilled
 ldi r24,lo8(TitleMore)
 ldi r25,hi8(TitleMore)
.Ltitle_refilled:
 ldi r21,8
.Ltitle_bit:
 lsl r18
 mov r30,r20
 adc r30,r1
 subi r30,-112
 ldi r31,hi8(TitleBits)
 lpm r20,Z
 dec r21
 cpi r20,TITLE_HUFFMAN_LEAF_START
 brlo .Ltitle_node
 mov r30,r20
 subi r30,-112
 ldi r31,hi8(TitleBits)
 lpm r20,Z
 st X+,r20
 subi r22,1
 sbci r23,0
 brne .Ltitle_pixel
 ret
.size JoustDecodeTitle,.-JoustDecodeTitle

#include "joust_asm_offsets.h"
.section .text.JoustDrawTitleArt,"ax",@progbits
.global JoustDrawTitleArt
JoustDrawTitleArt:
 lds r18,ram+JO_LeftFlameAnimationIndex
 ldi r30,lo8(TitleBorderColors)
 ldi r31,hi8(TitleBorderColors)
 add r30,r18
 adc r31,r1
 lpm r22,Z
 ldi r24,6
 call SetPaletteColor
 ldi r30,lo8(vram+64)
 ldi r31,hi8(vram+64)
 ldi r18,128
 clr r20
 st Z+,r18
 st Z+,r18
 ldi r19,10
 rcall .Ltitle_logo
 adiw r30,8
 st Z+,r18
 ldi r19,11
 rcall .Ltitle_logo
 adiw r30,8
 ldi r19,12
 rcall .Ltitle_logo
 adiw r30,8
 ldi r19,12
 rcall .Ltitle_logo
 ldi r26,lo8(ram_tiles+45*32)
 ldi r27,hi8(ram_tiles+45*32)
 clr r20
.Ltitle_border_tile:
 clr r21
.Ltitle_border_row:
 mov r22,r21
 lds r24,ram+JO_MenuJoyDebounceTimer
 sub r22,r24
 cpi r20,1
 brne .Ltitle_border_phase
 subi r22,6
.Ltitle_border_phase:
 andi r22,7
 ldi r30,lo8(TitleBorderBits)
 ldi r31,hi8(TitleBorderBits)
 add r30,r22
 adc r31,r1
 lpm r18,Z
 cpi r20,2
 breq .Ltitle_border_bits
 andi r18,252
 tst r20
 breq .Ltitle_border_bits
 lsr r18
 lsr r18
.Ltitle_border_bits:
 ldi r19,4
.Ltitle_border_pair:
 clr r22
 sbrc r18,7
 ori r22,6
 sbrc r18,6
 ori r22,96
 lsl r18
 lsl r18
 mov r30,r22
 ldi r31,hi8(PaletteStandardToExtendedTable)
 lpm r22,Z
 st X+,r22
 dec r19
 brne .Ltitle_border_pair
 inc r21
 cpi r21,8
 brlo .Ltitle_border_row
 inc r20
 cpi r20,3
 brlo .Ltitle_border_tile
 ldi r30,lo8(vram)
 ldi r31,hi8(vram)
 ldi r19,23
.Ltitle_edges:
 ldi r18,45
 st Z,r18
 adiw r30,19
 inc r18
 st Z+,r18
 dec r19
 brne .Ltitle_edges
 ldi r26,lo8(vram)
 ldi r27,hi8(vram)
 ldi r30,lo8(vram+22*20)
 ldi r31,hi8(vram+22*20)
 ldi r19,20
 ldi r18,47
.Ltitle_horizontal:
 st X+,r18
 st Z+,r18
 dec r19
 brne .Ltitle_horizontal
 ret
.Ltitle_logo:
 st Z+,r20
 inc r20
 dec r19
 brne .Ltitle_logo
 ret
