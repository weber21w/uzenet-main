/* AVR-GCC ABI: x=r24, worldY=r23:r22, source=r20, flags=r18.
 * Only call-clobbered registers; delegates all clipped tiles to ArcadeBlitFragment
 * (aligned 16x16 bank-0 actors are handled directly by fused Actor in actor_quad.s). */
#include <defines.h>
.section .text.ArcadeBlitTile,"ax",@progbits
.global ArcadeBlitTile
.type ArcadeBlitTile,@function
ArcadeBlitTile:
    lds r25,arcade_draw_closed
    tst r25
    breq 1f
    ret
1:
    cpi r24,SCREEN_TILES_H*8
    brlo 3f
    ret
3:
    cpi r22,lo8(VRAM_TILES_V*8)
    ldi r25,hi8(VRAM_TILES_V*8)
    cpc r23,r25
    brlo 4f
    ret
4:
    lds r21,arcade_camera_y
    mov r19,r21
    cpi r19,16
    brsh 5f
    ldi r19,16
5:
    movw r26,r22
    adiw r26,8
    cp r19,r26
    cpc r1,r27
    brlo 6f
    ret
6:
    mov r26,r21
    clr r27
    subi r26,lo8(-(SCREEN_TILES_V*8))
    sbci r27,hi8(-(SCREEN_TILES_V*8))
    cp r22,r26
    cpc r23,r27
    brlo 7f
    ret
7:
    /* X/Y travel in registers; the packed blitters read only tile/flags. */
    sts sprites+2,r20
    sts sprites+3,r18
    rjmp ArcadeBlitFragment
.size ArcadeBlitTile,.-ArcadeBlitTile
