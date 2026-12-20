#include "config.h"
#ifdef DIRECT_COMPACT_KEYS
/* Restore only the cache tail; VRAM0..248 is refetched after retired scratch.
 * Postincrement makes ordinary ROM cells five clocks before group overhead.
 * Original tile IDs occupy the two fixed alignment gaps beside RAM tiles. */
.macro restore_cell
 ld r30,X+
 cpi r30,DIRECT_TILES
 brsh .Lkeep\@
#ifdef DIRECT_TILE_COW
 subi r30,lo8(-(direct_shadow_ids))
 ldi r31,hi8(direct_shadow_ids)
#else
 cpi r30,28
 brsh .Lhigh\@
 subi r30,lo8(-(direct_original_low))
 ldi r31,hi8(direct_original_low)
 rjmp .Lfetch\@
.Lhigh\@:
#ifdef DIRECT_RGB_REVERSE
 clr r31
 subi r30,lo8(-(direct_original_high-28))
 sbci r31,hi8(-(direct_original_high-28))
#else
 subi r30,lo8(-(direct_original_high-28))
 ldi r31,hi8(direct_original_high-28)
#endif
#endif
.Lfetch\@:
 ld r18,Z
 st -X,r18
 adiw r26,1
.Lkeep\@:
.endm
.section .text.MmDirectRestoreMap,"ax",@progbits
.global MmDirectRestoreMap
.type MmDirectRestoreMap,@function
MmDirectRestoreMap:
 ldi r26,lo8(vram+249)
 ldi r27,hi8(vram+249)
.rept 3
 restore_cell
.endr
#ifdef DIRECT_TILE_COW
 ldi r20,70
#else
 ldi r20,98
#endif
1:
.rept 4
 restore_cell
.endr
 dec r20
 breq 2f
 rjmp 1b
2:ret
.size MmDirectRestoreMap,.-MmDirectRestoreMap

/* Shift the retained cache one map row. Unlike the byte-counted libc
 * memmove these fixed-size copies update their count once per seven bytes.
 * Overlapping ranges require ascending or descending address order. */
.section .text.MmDirectScrollMapForward,"ax",@progbits
.global MmDirectScrollMapForward
.type MmDirectScrollMapForward,@function
MmDirectScrollMapForward:
 ldi r26,lo8(vram+277)
 ldi r27,hi8(vram+277)
 ldi r30,lo8(vram+249)
 ldi r31,hi8(vram+249)
.rept 3
 ld r0,X+
 st Z+,r0
.endr
#ifdef DIRECT_TILE_COW
 ldi r20,44
#else
 ldi r20,52
#endif
3:
.rept 7
 ld r0,X+
 st Z+,r0
.endr
 dec r20
 brne 3b
 ret
.size MmDirectScrollMapForward,.-MmDirectScrollMapForward
.section .text.MmDirectScrollMapBackward,"ax",@progbits
.global MmDirectScrollMapBackward
.type MmDirectScrollMapBackward,@function
MmDirectScrollMapBackward:
 ldi r26,lo8(vram+DIRECT_VRAM_BYTES-28)
 ldi r27,hi8(vram+DIRECT_VRAM_BYTES-28)
 ldi r30,lo8(vram+DIRECT_VRAM_BYTES)
 ldi r31,hi8(vram+DIRECT_VRAM_BYTES)
.rept 3
 ld r0,-X
 st -Z,r0
.endr
#ifdef DIRECT_TILE_COW
 ldi r20,44
#else
 ldi r20,52
#endif
4:
.rept 7
 ld r0,-X
 st -Z,r0
.endr
 dec r20
 brne 4b
 ret
.size MmDirectScrollMapBackward,.-MmDirectScrollMapBackward
#endif
