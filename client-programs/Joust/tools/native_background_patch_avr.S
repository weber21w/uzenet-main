/* slot=r24, flash recipe=r23:r22. Fuse tile copy and its first-3-row patch.
 * ROM/RAM palette pair pages are aligned by the private linker assertions. */
#include "joust_asm_offsets.h"
.section .text.JoustPatchBackground,"ax",@progbits
.global JoustPatchBackground
.type JoustPatchBackground,@function
JoustPatchBackground:
 push r16
 push r17
 mov r19,r24
 movw r30,r22
 lpm r18,Z+
 movw r22,r30
 lpm r21,Z
 mov r20,r18
 andi r20,127
 ldi r24,32
 mul r20,r24
 movw r24,r0
 subi r24,lo8(-(JoustUzeboxTileBankBg))
 sbci r25,hi8(-(JoustUzeboxTileBankBg))
 ldi r20,32
 mul r19,r20
 movw r26,r0
 subi r26,lo8(-(ram_tiles))
 sbci r27,hi8(-(ram_tiles))
 clr r1
 ldi r19,3
.Lpatch_row:
 movw r30,r22
 lpm r16,Z+
 movw r22,r30
 ldi r17,4
.Lpatch_pair:
 movw r30,r24
 lpm r20,Z+
 movw r24,r30
 mov r30,r20
 ldi r31,hi8(PaletteExtendedToStandardTable)
 lpm r20,Z
 mov r30,r20
 swap r30
 andi r30,15
 andi r20,15
 sbrs r18,7
 rjmp .Lpatch_bridge
 cpi r20,JO_BG_GREY
 brne 1f
 mov r20,r21
1: cpi r30,JO_BG_GREY
 brne .Lpatch_store
 mov r30,r21
 rjmp .Lpatch_store
.Lpatch_bridge:
 cpi r20,JO_BG_GOLD
 breq 1f
 tst r20
 brne 2f
1: clr r20
 sbrc r16,0
 ldi r20,JO_BG_GOLD
2: cpi r30,JO_BG_GOLD
 breq 3f
 tst r30
 brne .Lpatch_store
3: clr r30
 sbrc r16,1
 ldi r30,JO_BG_GOLD
.Lpatch_store:
 swap r30
 or r20,r30
 mov r30,r20
 ldi r31,hi8(PaletteStandardToExtendedTable)
 lpm r20,Z
 st X+,r20
 lsr r16
 lsr r16
 dec r17
 brne .Lpatch_pair
 dec r19
 brne .Lpatch_row
 movw r30,r24
 ldi r19,20
1: lpm r0,Z+
 st X+,r0
 dec r19
 brne 1b
 pop r17
 pop r16
 ret
.size JoustPatchBackground,.-JoustPatchBackground
