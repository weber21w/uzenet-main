/* SPDX-License-Identifier: GPL-3.0-or-later
 * Validate an immutable published SPRS v2 field and commit its compact view.
 * r25:r24=96-byte view, r22=field0/1. Return r24=status0/1/2 and r23:r22=
 * payload bytes (zero on error). Preserve r1-r17/Y; requires r1=0.
 * status1=bad header/offset/count, status2=invalid field (no effects).
 * Every row span is odd15..101, stays inside the declared payload, and equals
 * its packet count+1. Packet masks/data are not validated by this metadata API.
 * No view writes precede complete validation. No caller scratch is needed;
 * the 64-byte header is stack-owned. Raw rows, source RAM/LUT and SPI memory
 * are never written. Caller owns SPI, keeps the field stable and loads while
 * scanout is inactive. Success is a copy, not an interrupt-atomic publication.
 */
#include <avr/io.h>
#include "sparse_config.h"
#include "sparse_repeat_frame.h"
#include "sparse_view.h"
.macro REPEAT_VIEW_FIELD offset
    movw r22,r6
    subi r22,lo8(-(\offset))
    sbci r23,hi8(-(\offset))
    ldi r24,1
.endm
.macro REPEAT_VIEW_CHECK offset,value
    ldd r18,Y+\offset
    cpi r18,\value
    SPARSE_FAR_NE .Lrepeat_view_bad
.endm
.section .text.spy_repeat_view_load,"ax",@progbits
.global spy_repeat_view_load
spy_repeat_view_load:
    cpi r22,2
    brlo .Lrepeat_view_argument
    ldi r24,2
    clr r22
    clr r23
    ret
.Lrepeat_view_argument:
    SPARSE_ENTER
    sbi _SFR_IO_ADDR(PORTA),PA4 /* Abandon any pending sequential read. */
    ldi r18,lo8(SPY_REPEAT_FRAME0)
    mov r6,r18
    ldi r18,hi8(SPY_REPEAT_FRAME0)
    mov r7,r18
    tst r22
    breq .Lrepeat_view_base
    ldi r18,lo8(SPY_REPEAT_FRAME1)
    mov r6,r18
    ldi r18,hi8(SPY_REPEAT_FRAME1)
    mov r7,r18
.Lrepeat_view_base:
    ldi r18,64
.Lrepeat_view_reserve:
    push r1
    dec r18
    brne .Lrepeat_view_reserve
    in r12,_SFR_IO_ADDR(SPL)
    in r13,_SFR_IO_ADDR(SPH)
    ldi r18,1
    add r12,r18
    adc r13,r1
    REPEAT_VIEW_FIELD 0
    movw r20,r12
    ldi r18,64
    clr r19
    call SpiRamReadInto
    movw r28,r12
    REPEAT_VIEW_CHECK 0,'S'
    REPEAT_VIEW_CHECK 1,'P'
    REPEAT_VIEW_CHECK 2,'R'
    REPEAT_VIEW_CHECK 3,'S'
    REPEAT_VIEW_CHECK 4,2
    REPEAT_VIEW_CHECK 7,0
    REPEAT_VIEW_CHECK 8,240
    REPEAT_VIEW_CHECK 9,0
    REPEAT_VIEW_CHECK 12,64
    REPEAT_VIEW_CHECK 13,0
    REPEAT_VIEW_CHECK 14,lo8(SPY_REPEAT_FRAME_PIXELS)
    REPEAT_VIEW_CHECK 15,hi8(SPY_REPEAT_FRAME_PIXELS)
    movw r26,r12
    adiw r26,48
    ldi r19,16
.Lrepeat_view_reserved:
    ld r18,X+
    tst r18
    SPARSE_FAR_NE .Lrepeat_view_bad
    dec r19
    brne .Lrepeat_view_reserved
    ldd r10,Y+10
    ldd r11,Y+11
    ldi r18,lo8(240*15)
    ldi r19,hi8(240*15)
    cp r10,r18
    cpc r11,r19
    SPARSE_FAR_HS .Lrepeat_view_upper
    rjmp .Lrepeat_view_bad
.Lrepeat_view_upper:
    ldi r18,lo8(SPY_REPEAT_MAX_PIXEL_BYTES+1)
    ldi r19,hi8(SPY_REPEAT_MAX_PIXEL_BYTES+1)
    cp r10,r18
    cpc r11,r19
    SPARSE_FAR_HS .Lrepeat_view_bad
    REPEAT_VIEW_FIELD SPY_REPEAT_FRAME_OFFSETS
    call SpiRamReadU16
    or r24,r25
    SPARSE_FAR_NE .Lrepeat_view_bad
    REPEAT_VIEW_FIELD (SPY_REPEAT_FRAME_OFFSETS+2)
    movw r2,r22
    clr r8
    clr r9
    ldi r17,240
.Lrepeat_view_row:
    movw r22,r2
    ldi r24,1
    call SpiRamReadU16
    movw r4,r24
    sub r24,r8
    sbc r25,r9
    SPARSE_FAR_HS .Lrepeat_view_positive
    rjmp .Lrepeat_view_bad
.Lrepeat_view_positive:
    tst r25
    SPARSE_FAR_NE .Lrepeat_view_bad
    cpi r24,15
    brsh .Lrepeat_view_lower
    rjmp .Lrepeat_view_bad
.Lrepeat_view_lower:
    cpi r24,102
    SPARSE_FAR_HS .Lrepeat_view_bad
    sbrs r24,0
    rjmp .Lrepeat_view_bad
    mov r16,r24
    dec r16
    cp r10,r4
    cpc r11,r5
    SPARSE_FAR_HS .Lrepeat_view_inside
    rjmp .Lrepeat_view_bad
.Lrepeat_view_inside:
    REPEAT_VIEW_FIELD SPY_REPEAT_FRAME_PIXELS
    add r22,r8
    adc r23,r9
    /* The resident source-RAM adapter wraps byte reads. Read the physical
     * prefix and its first packet byte with the raw word primitive instead;
     * the validated minimum row span guarantees that both bytes exist. */
    call SpiRamReadU16
    cp r24,r16
    SPARSE_FAR_NE .Lrepeat_view_bad
    movw r8,r4
    ldi r18,2
    add r2,r18
    adc r3,r1
    dec r17
    SPARSE_FAR_NE .Lrepeat_view_row
    cp r8,r10
    cpc r9,r11
    SPARSE_FAR_NE .Lrepeat_view_bad
    /* All checks passed. Keep raw row storage untouched, even on success. */
    REPEAT_VIEW_FIELD SPY_REPEAT_FRAME_PALETTES
    movw r20,r14
    ldi r18,60
    clr r19
    call SpiRamReadInto
    movw r26,r12
    adiw r26,16
    movw r30,r14
    adiw r30,SPY_VIEW_COLORS
    ldi r18,32
.Lrepeat_view_colors:
    ld r19,X+
    st Z+,r19
    dec r18
    brne .Lrepeat_view_colors
    ldd r18,Y+5
    st Z+,r18
    ldd r18,Y+6
    st Z+,r18
    st Z+,r10
    st Z,r11
    movw r22,r10
    clr r24
    rjmp .Lrepeat_view_leave
.Lrepeat_view_bad:
    ldi r24,1
    clr r22
    clr r23
.Lrepeat_view_leave:
    ldi r18,64
.Lrepeat_view_release:
    pop r0
    dec r18
    brne .Lrepeat_view_release
    SPARSE_LEAVE
