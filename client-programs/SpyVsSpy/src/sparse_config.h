#pragma once
/* Per-line scratch, disjoint from the full source RAM and palette LUT.
 * Pixels: low nibble=identity, bit6=original BG opacity, bit7=sprite claimed.
 * No cell/tile quota applies across a field. The per-line 4bpp bound follows
 * first-eight OAM admission, including for 8x16 sprites (eight pixels wide).
 */
#define SPY_SPARSE_PIXELS 0
#define SPY_SPARSE_ENCODED 0 /* successful packing replaces the pixel prefix */
#define SPY_SPARSE_MAX_ENCODED 100
#define SPY_SPARSE_PALETTE_ROW 256 /* 16 values, one per 16 horizontal pixels */
#define SPY_SPARSE_CHR_ROW 272 /* four original decoded 4bpp bytes */
#define SPY_SPARSE_LENGTH 276
#define SPY_SPARSE_ADMITTED 277
#define SPY_SPARSE_BYTES 278
.macro SPARSE_PTR low,high,offset
    movw \low,r14
    subi \low,lo8(-(\offset))
    sbci \high,hi8(-(\offset))
.endm
.macro SPARSE_ENTER
    .irp n,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,28,29
    push r\n
    .endr
    movw r14,r24
.endm
.macro SPARSE_LEAVE
    .irp n,29,28,17,16,15,14,13,12,11,10,9,8,7,6,5,4,3,2
    pop r\n
    .endr
    ret
.endm
.macro SPARSE_FAR_EQ target
    brne .Lsparse_skip\@
    rjmp \target
.Lsparse_skip\@:
.endm
.macro SPARSE_FAR_NE target
    breq .Lsparse_skip\@
    rjmp \target
.Lsparse_skip\@:
.endm
.macro SPARSE_FAR_HS target
    brlo .Lsparse_skip\@
    rjmp \target
.Lsparse_skip\@:
.endm
