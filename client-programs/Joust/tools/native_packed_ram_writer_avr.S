#include "joust_asm_offsets.h"
#if JOUST_PACKED_BIRD_FLAGS
/* addr r24:r25, value r22. Subtract successive interval bases in place;
 * each unsigned word comparison still rejects underflow and high-byte aliases.
 * Packed destinations tail-call the existing encoded writer. Only the direct
 * path saves value across the checked translator; no callee-saved registers. */
.section .text.JoustWritePackedRam,"ax",@progbits
.global JoustWritePackedRam
.type JoustWritePackedRam,@function
JoustWritePackedRam:
.macro PACKED_INTERVAL base, previous, count, code
    subi r24,lo8(\base-\previous)
    sbci r25,hi8(\base-\previous)
    ldi r18,\code
    cpi r24,\count
    cpc r25,r1
    brlo .Lpacked_write_code
.endm
#ifdef JO_WavePackedFlags
    PACKED_INTERVAL 0x0098,0,5,0
    PACKED_INTERVAL 0x00f3,0x0098,10,32
#else
    PACKED_INTERVAL 0x00f3,0,10,32
#endif
#ifdef JO_FootstepPackedFlags
    PACKED_INTERVAL 0x1ff2,0x00f3,10,175
    PACKED_INTERVAL 0x2272,0x1ff2,25,64
#else
    PACKED_INTERVAL 0x2272,0x00f3,25,64
#endif
    PACKED_INTERVAL 0x014a,0x2272,10,96
    PACKED_INTERVAL 0x233a,0x014a,25,128
    PACKED_INTERVAL 0x202e,0x233a,10,160
#ifdef JO_WavePackedFlags
    PACKED_INTERVAL 0x26c1,0x202e,3,5
    subi r24,lo8(-0x26c1)
    sbci r25,hi8(-0x26c1)
#else
    subi r24,lo8(-0x202e)
    sbci r25,hi8(-0x202e)
#endif
    push r22
    call JoustRam_Translate
    movw r30,r24
    subi r30,lo8(-(ram))
    sbci r31,hi8(-(ram))
    pop r22
    st Z,r22
    ret
.Lpacked_write_code:
    add r24,r18
    jmp JoustPackedWriteCode
.size JoustWritePackedRam,.-JoustWritePackedRam
#endif
