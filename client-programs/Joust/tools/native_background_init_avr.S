#include "joust_asm_offsets.h"
#if JOUST_PACKED_BIRD_FLAGS
/* All scatter spans are checked during generation. Distinct palette spans
 * are copied directly; foreground RAM is nonvolatile and there are no calls. */
.section .text.UpdateDLWithBackgroundSprites,"ax",@progbits
.global UpdateDLWithBackgroundSprites
.type UpdateDLWithBackgroundSprites,@function
UpdateDLWithBackgroundSprites:
    ldi r30,lo8(JoustBackgroundInitRows)
    ldi r31,hi8(JoustBackgroundInitRows)
    ldi r18,JOUST_BACKGROUND_INIT_COUNT
.Lbackground_row:
    lpm r26,Z+
    lpm r27,Z+
    subi r26,lo8(-(ram))
    sbci r27,hi8(-(ram))
    .rept 4
    lpm r0,Z+
    st X+,r0
    .endr
    dec r18
    brne .Lbackground_row
.macro BACKGROUND_PALETTE table,offset
    ldi r30,lo8(\table)
    ldi r31,hi8(\table)
    ldi r26,lo8(ram+\offset)
    ldi r27,hi8(ram+\offset)
    ldi r18,10
1:  lpm r0,Z+
    st X+,r0
    dec r18
    brne 1b
.endm
    BACKGROUND_PALETTE BirdPaletteAndWidthLUT,JO_BirdObjectPaletteAndWidth
    BACKGROUND_PALETTE RiderPaletteAndWidthLUT,JO_RiderObjectPaletteAndWidth
    /* Legacy RenderListCount has no native reader. */
    sts ram+JO_RenderListDirty,r1
    ret
.size UpdateDLWithBackgroundSprites,.-UpdateDLWithBackgroundSprites
#include "joust_background_init.inc"
#endif
