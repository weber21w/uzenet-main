/* SPDX-License-Identifier: GPL-3.0-or-later
 * Validated compact scanout metadata, with phase-owned raw-row scratch.
 * load: dest96 r25:r24, scratch246 r23:r22, field0/1 r20.
 * Scratch/destination must be disjoint. Both stay unchanged on validation
 * error. Success returns r24=0 and payload r23:r22; errors match schedule_load.
 * Preserves r1-r17/Y. After return scratch can be reused as raw row buffers.
 * palette: LUT r25:r24, view96 r23:r22; same ABI as palette_cache.
 * No source, external-memory or executable-flash writes.
 */
#include "sparse_schedule.h"
#include "sparse_view.h"
.section .text.spy_sparse_view_load,"ax",@progbits
.global spy_sparse_view_load
spy_sparse_view_load:
    push r14
    push r15
    push r16
    push r17
    movw r14,r24
    movw r16,r22
    movw r24,r22
    mov r22,r20
    call spy_sparse_schedule_load
    tst r24
    brne .Lview_done
    movw r26,r16
    subi r26,lo8(-SPY_SCHEDULE_PALETTES)
    sbci r27,hi8(-SPY_SCHEDULE_PALETTES)
    movw r30,r14
    ldi r18,SPY_VIEW_BYTES
.Lview_copy:
    ld r19,X+
    st Z+,r19
    dec r18
    brne .Lview_copy
.Lview_done:
    pop r17
    pop r16
    pop r15
    pop r14
    ret
.section .text.spy_sparse_view_palette,"ax",@progbits
.global spy_sparse_view_palette
spy_sparse_view_palette:
    /* The existing converter reads only colors210..241 and mask243.
     * Bias its logical base so all actual loads stay inside view60..93;
     * it never reads the missing 150-byte count array or palette maps. */
    subi r22,lo8(SPY_SCHEDULE_PALETTES)
    sbci r23,hi8(SPY_SCHEDULE_PALETTES)
    jmp spy_sparse_palette_cache
