#include "joust_asm_offsets.h"
#if JOUST_PACKED_BIRD_FLAGS
/* Generic encoded access: type in bits 5..7, slot in bits 0..4.
 * Defined C inputs have type 1..7. Types 5..7 use the final direction field.
 * No variable shifts or local context. Noncanonical direction 2 stays 2. */
.macro PACKED_CODE_ADDRESS
    mov r18,r24
    andi r24,31
    ldi r30,lo8(ram+JO_ObjectPackedFlags)
    ldi r31,hi8(ram+JO_ObjectPackedFlags)
    add r30,r24
    adc r31,r1
    ld r24,Z
.endm
.section .text.JoustPackedReadCode,"ax",@progbits
.global JoustPackedReadCode
.type JoustPackedReadCode,@function
JoustPackedReadCode:
#ifdef JO_WavePackedFlags
    cpi r24,8
    brsh .Lread_object
    mov r18,r24
    lds r24,ram+JO_WavePackedFlags
    rjmp .Lwave_read_test
.Lwave_read_shift:
    lsr r24
    dec r18
.Lwave_read_test:
    tst r18
    brne .Lwave_read_shift
    andi r24,1
    ret
.Lread_object:
#endif
    PACKED_CODE_ADDRESS
#ifdef JO_FootstepPackedFlags
    cpi r18,175
    brlo .Lread_existing
    cpi r18,185
    brsh .Lread_existing
    swap r24
    lsr r24
    andi r24,7
    ret
.Lread_existing:
#endif
    cpi r18,64
    brlo .Lread_bit0
    cpi r18,96
    brlo .Lread_bit1
    cpi r18,128
    brlo .Lread_bit2
    cpi r18,160
    brlo .Lread_dir3
    swap r24
    lsr r24
    rjmp .Lread_direction
.Lread_dir3:
    lsr r24
    lsr r24
    lsr r24
.Lread_direction:
    andi r24,3
    cpi r24,3
    brne .Lread_done
    ser r24
.Lread_done:
    ret
.Lread_bit2:
    lsr r24
.Lread_bit1:
    lsr r24
.Lread_bit0:
    andi r24,1
    ret
.size JoustPackedReadCode,.-JoustPackedReadCode

.section .text.JoustPackedWriteCode,"ax",@progbits
.global JoustPackedWriteCode
.type JoustPackedWriteCode,@function
JoustPackedWriteCode:
#ifdef JO_WavePackedFlags
    cpi r24,8
    brsh .Lwrite_object
    ldi r18,1
    rjmp .Lwave_write_test
.Lwave_write_shift:
    lsl r18
    dec r24
.Lwave_write_test:
    tst r24
    brne .Lwave_write_shift
    lds r24,ram+JO_WavePackedFlags
    sbrs r22,0
    rjmp .Lwave_write_clear
    or r24,r18
    rjmp .Lwave_write_done
.Lwave_write_clear:
    com r18
    and r24,r18
.Lwave_write_done:
    sts ram+JO_WavePackedFlags,r24
    ret
.Lwrite_object:
#endif
    PACKED_CODE_ADDRESS
#ifdef JO_FootstepPackedFlags
    cpi r18,175
    brlo .Lwrite_existing
    cpi r18,185
    brsh .Lwrite_existing
    bst r22,0
    bld r24,5
    bst r22,1
    bld r24,6
    bst r22,2
    bld r24,7
    rjmp .Lwrite_done
.Lwrite_existing:
#endif
    cpi r18,64
    brlo .Lwrite_bit0
    cpi r18,96
    brlo .Lwrite_bit1
    cpi r18,128
    brlo .Lwrite_bit2
    cpi r18,160
    brlo .Lwrite_dir3
    bst r22,0
    bld r24,5
    bst r22,7
    bld r24,6
    rjmp .Lwrite_done
.Lwrite_dir3:
    bst r22,0
    bld r24,3
    bst r22,7
    bld r24,4
    rjmp .Lwrite_done
.Lwrite_bit0:
    bst r22,0
    bld r24,0
    rjmp .Lwrite_done
.Lwrite_bit1:
    bst r22,0
    bld r24,1
    rjmp .Lwrite_done
.Lwrite_bit2:
    bst r22,0
    bld r24,2
.Lwrite_done:
    st Z,r24
    ret
.size JoustPackedWriteCode,.-JoustPackedWriteCode
#endif
