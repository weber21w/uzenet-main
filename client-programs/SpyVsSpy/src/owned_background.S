/* Retained static-room background: ten palette selectors and forty packed
 * 2bpp identity bytes per cropped source row. Original opacity is exactly
 * index!=0. Source NT/CHR work rebuilds this only after an actual BG change.
 * Cache lives at$10800..$133BF; no runtime instruction or captured art feed.
 */
#include "sparse_config.h"
#include "owned_config.h"
#define CACHE SPY_OWNED_BG_BASE
#define WORK spy_owned_workspace
.section .text.spy_owned_background_store,"ax",@progbits
.global spy_owned_background_store
spy_owned_background_store:
    SPARSE_ENTER
    SPARSE_PTR r26,r27,SPY_OWNED_PALETTE_ROW+3
    SPARSE_PTR r30,r31,160
    ldi r18,10
.Lowned_bg_store_palette:
    ld r19,X+
    st Z+,r19
    dec r18
    brne .Lowned_bg_store_palette
    SPARSE_PTR r26,r27,0
    ldi r17,40
.Lowned_bg_pack:
    clr r20
    .irp shift,0,2,4,6
    ld r19,X+
    andi r19,3
    .rept \shift
    lsl r19
    .endr
    or r20,r19
    .endr
    st Z+,r20
    dec r17
    brne .Lowned_bg_pack
    rcall .Lowned_bg_address
    SPARSE_PTR r20,r21,160
    ldi r18,50
    clr r19
    call SpiRamWriteFrom
    SPARSE_LEAVE
.Lowned_bg_address:
    mov r18,r2
    subi r18,8
    ldi r19,50
    mul r18,r19
    movw r22,r0
    clr r1
    subi r22,lo8(-CACHE)
    sbci r23,hi8(-CACHE)
    ldi r24,1
    ret
