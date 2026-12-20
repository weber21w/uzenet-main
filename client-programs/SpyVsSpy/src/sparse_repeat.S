/* SPDX-License-Identifier: GPL-3.0-or-later
 * Lossless adjacent-cell compression of a validated native raw row.
 * r25:r24 = 278-byte producer workspace, r22 = old raw length68..100.
 * Palette selectors are sixteen bytes at workspace+256 (one per two cells).
 * Success: r24=0, r22=actual bytes, r23=0 legacy /1 repeat packet.
 * Invalid mask/length: r24=1,r22=r23=0; workspace remains unchanged.
 * Preserve r1-r17/Y, clobber X/Z/r18-r25/flags; requires r1=0.
 * Scratch128..227 is phase-owned; canonical source RAM and SPI are untouched.
 * Repeat packet: ffffffff marker, original mask32, repeat mask32, payload.
 * Repeats require the previous cell's four pair indexes AND palette to match.
 * Cell0 never repeats. An eight-byte header cost must be strictly recovered.
 */
#include "sparse_config.h"
.macro REPEAT_SHIFT low,a,b,high
    lsr \high
    ror \b
    ror \a
    ror \low
.endm
.section .text.spy_sparse_repeat,"ax",@progbits
.global spy_sparse_repeat
spy_sparse_repeat:
    cpi r22,68
    brsh .Lrepeat_argument_low
    rjmp .Lrepeat_bad_argument
.Lrepeat_argument_low:
    cpi r22,101
    SPARSE_FAR_HS .Lrepeat_bad_argument
    sbrc r22,0
    rjmp .Lrepeat_bad_argument
    SPARSE_ENTER
    movw r28,r24
    movw r26,r24
    clr r20
    .rept 4
    ld r24,X+
    mov r19,r24
    lsr r19
    andi r19,0x55
    sub r24,r19
    mov r19,r24
    andi r24,0x33
    lsr r19
    lsr r19
    andi r19,0x33
    add r24,r19
    mov r19,r24
    swap r19
    add r24,r19
    andi r24,15
    add r20,r24
    .endr
    cpi r20,17
    SPARSE_FAR_HS .Lrepeat_bad
    lsl r20
    subi r20,lo8(-68)
    cp r20,r22
    SPARSE_FAR_NE .Lrepeat_bad
    /* Keep the complete old packet away from output expansion/headers. */
    movw r26,r28
    movw r30,r28
    subi r30,lo8(-128)
    sbci r31,hi8(-128)
    mov r24,r22
.Lrepeat_shadow:
    ld r25,X+
    st Z+,r25
    dec r24
    brne .Lrepeat_shadow
    ldd r2,Y+0
    ldd r3,Y+1
    ldd r4,Y+2
    ldd r5,Y+3
    clr r6
    clr r7
    clr r8
    clr r9
    clr r18 /* recovered payload bytes */
    ldi r23,15
    movw r26,r28
    subi r26,lo8(-132)
    sbci r27,hi8(-132)
    movw r30,r28
    inc r31 /* palette selectors: workspace+256 */
    ldi r24,32
.Lrepeat_compare_cell:
    sbrs r24,0
    ld r20,Z+
    ldi r21,2
    sbrc r2,0
    rjmp .Lrepeat_full
    ld r25,X+
    mov r14,r25
    and r14,r23
    swap r25
    and r25,r23
    mov r15,r25
    ld r25,X+
    mov r16,r25
    andi r16,15
    swap r25
    andi r25,15
    mov r17,r25
    rjmp .Lrepeat_compare
.Lrepeat_full:
    ldi r21,4
    ld r14,X+
    ld r15,X+
    ld r16,X+
    ld r17,X+
.Lrepeat_compare:
    cpi r24,32
    breq .Lrepeat_different
    cp r14,r10
    cpc r15,r11
    cpc r16,r12
    cpc r17,r13
    cpc r20,r19
    brne .Lrepeat_different
    add r18,r21
    sec
    rjmp .Lrepeat_flag
.Lrepeat_different:
    clc
.Lrepeat_flag:
    ror r9
    ror r8
    ror r7
    ror r6
    movw r10,r14
    movw r12,r16
    mov r19,r20
    REPEAT_SHIFT r2,r3,r4,r5
    dec r24
    brne .Lrepeat_compare_cell
    cpi r18,9
    brsh .Lrepeat_encode
    clr r23
    rjmp .Lrepeat_ok
.Lrepeat_encode:
    ldi r24,255
    std Y+0,r24
    std Y+1,r24
    std Y+2,r24
    std Y+3,r24
    movw r26,r28
    subi r26,lo8(-128)
    sbci r27,hi8(-128)
    ld r2,X+
    ld r3,X+
    ld r4,X+
    ld r5,X+
    std Y+4,r2
    std Y+5,r3
    std Y+6,r4
    std Y+7,r5
    std Y+8,r6
    std Y+9,r7
    std Y+10,r8
    std Y+11,r9
    movw r30,r28
    adiw r30,12
    ldi r24,32
.Lrepeat_emit_cell:
    ldi r21,2
    sbrc r2,0
    ldi r21,4
    sbrc r6,0
    rjmp .Lrepeat_skip
.Lrepeat_copy:
    ld r25,X+
    st Z+,r25
    dec r21
    brne .Lrepeat_copy
    rjmp .Lrepeat_next
.Lrepeat_skip:
    add r26,r21
    adc r27,r1
.Lrepeat_next:
    REPEAT_SHIFT r2,r3,r4,r5
    REPEAT_SHIFT r6,r7,r8,r9
    dec r24
    brne .Lrepeat_emit_cell
    subi r22,lo8(-8)
    sub r22,r18
    ldi r23,1
.Lrepeat_ok:
    clr r24
    SPARSE_LEAVE
.Lrepeat_bad:
    ldi r24,1
    clr r22
    clr r23
    SPARSE_LEAVE
.Lrepeat_bad_argument:
    ldi r24,1
    clr r22
    clr r23
    ret
