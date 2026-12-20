#include "config.h"
#ifdef DIRECT_COMPACT_KEYS
/* uint16_t MaskSpan(flash pointer r25:r24, nonzero height r22).
 * Return row union r24 / intersection r25; no stack or SRAM workspace. */
.section .text.MmDirectMaskSpan,"ax",@progbits
.global MmDirectMaskSpan
.type MmDirectMaskSpan,@function
MmDirectMaskSpan:
    movw r30,r24
    clr r24
    ldi r25,255
1:  lpm r18,Z+
    or r24,r18
    and r25,r18
    dec r22
    brne 1b
    ret
.size MmDirectMaskSpan,.-MmDirectMaskSpan
#endif

/* Same adjacent-exchange sort as F04B, including equality. Sort only the
 * ground/index queue; leave projected poses in place. At most eight entries. */
.section .text.MmDirectSortPoses,"ax",@progbits
.global MmDirectSortPoses
MmDirectSortPoses:
    cpi r24,2
    brlo 4f
1:  mov r19,r24
    dec r19
    ldi r26,lo8(vram+80)
    ldi r27,hi8(vram+80)
2:  ld r20,X+
    ld r21,X+
    ld r18,X+
    movw r30,r26
    ld r22,Z
    ldd r23,Z+1
    ldd r25,Z+2
    cp r20,r22
    cpc r21,r23
    brlo 3f
    st -X,r25
    st -X,r23
    st -X,r22
    st Z+,r20
    st Z+,r21
    st Z,r18
    adiw r26,3
3:  dec r19
    brne 2b
    dec r24
    cpi r24,2
    brsh 1b
4:  ret

/* flash:r24, destination:r22, projected pose:r20, count:r18. All cells
 * retain native byte wrapping. Pose layout is x,y,pose-id,owner. */
.section .text.MmDirectEmitPose,"ax",@progbits
.global MmDirectEmitPose
MmDirectEmitPose:
    movw r26,r20
    ld r20,X+
    ld r21,X+
    movw r26,r22
    movw r30,r24
    tst r18
    breq 2f
1:  lpm r22,Z+
    add r22,r20
    st X+,r22
    lpm r22,Z+
    add r22,r21
    st X+,r22
    lpm r22,Z+
    st X+,r22
    dec r18
    brne 1b
2:  ret

#if DIRECT_COURSE == 3
/* Exact replacement of the sparse 105-byte frame and152-byte pose tables.
 * All105 frames and256 flag bytes are independently compared in the harness. */
.section .text.MmDirectActorPose,"ax",@progbits
.global MmDirectActorPose
.type MmDirectActorPose,@function
MmDirectActorPose:
 andi r22,67
 subi r24,4
 cpi r24,4
 brsh .Lactor_nonbanner
 subi r22,2
 cpi r22,2
 brsh .Lactor_absent
 lsl r24
 subi r24,-16
 add r24,r22
 ret
.Lactor_nonbanner:
 subi r24,64
 breq .Lactor_spring
 subi r24,21
 cpi r24,6
 brlo .Lactor_hazard
 subi r24,7
 cpi r24,7
 brsh .Lactor_absent
 mov r18,r22
 andi r18,3
 cpi r18,1
 brne .Lactor_absent
 lsl r24
 subi r24,-31
 sbrc r22,6
 inc r24
 ret
.Lactor_spring:
 ldi r24,24
 rjmp .Lactor_require_one
.Lactor_hazard:
 subi r24,-25
.Lactor_require_one:
 cpi r22,1
 brne .Lactor_absent
 ret
.Lactor_absent:
 ldi r24,255
 ret
.size MmDirectActorPose,.-MmDirectActorPose
#endif
