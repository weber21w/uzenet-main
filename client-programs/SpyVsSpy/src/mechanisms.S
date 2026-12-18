/* Native original door/lock mutations, stair-state queries and action requests.
 * r25:r24=loaded source ZP; raw $BFD2 takes original A in r20. Return
 * r24=status, r22=logical read result for $BFD2 or written byte for $BF87.
 * The latter is not source A (which restores X). Preserve r2-r17/Y, r1=0.
 * Original indices/ASL/ROL/subtraction-N behavior is retained. No opcode
 * dispatch; all source tables are data in the cached original PRG.
 */
#include "source_abi.h"
.macro MJEQ target
    brne .Lskip\@
    rjmp \target
.Lskip\@:
.endm
SPUBLIC spy_door_toggle_8cff,.Ldoor_toggle
SPUBLIC spy_lock_toggle_8d1d,.Llock_toggle
SPUBLIC spy_stair_toggle_bf87,.Lstair_toggle
SPUBLIC spy_stair_read_bfd2,.Lstair_read
SPUBLIC spy_action_request_fa47,.Laction
SPUBLIC spy_action_two_e33b,.Laction_two
SPUBLIC spy_action_one_e359,.Laction_one
SPUBLIC spy_stair_adjacent_bf6c,.Ladjacent

.section .text.spy_mechanisms,"ax",@progbits
.Ldoor_toggle:
    SCALL spy_room_edge_c9cb
    tst r24
    brne .Lreturn
    DREAD 0x059f
    tst r24
    MJEQ .Lok
    mov r12,r24
    rcall .Ldoor_byte_mask
    eor r20,r24
    rjmp .Ldoor_store
.Llock_toggle:
    DREAD 0x059f
    tst r24
    MJEQ .Lok
    mov r12,r24
    rcall .Ldoor_byte_mask
    ZSET 0x93,r20
    lsl r24
    eor r20,r24
.Ldoor_store:
    mov r18,r12
    dec r18
    lsr r18
    lsr r18
    ldi r22,lo8(0x057f)
    ldi r23,hi8(0x057f)
    add r22,r18
    adc r23,r1
    call spy_data_write
.Lok:
    clr r24
.Lreturn:
    ret
.Ldoor_byte_mask:
    mov r18,r12
    dec r18
    lsr r18
    lsr r18
    ldi r22,lo8(0x057f)
    ldi r23,hi8(0x057f)
    add r22,r18
    adc r23,r1
    call spy_data_read
    mov r20,r24
    mov r18,r12
    dec r18
    andi r18,3
    ldi r22,lo8(0x8d6a)
    ldi r23,hi8(0x8d6a)
    add r22,r18
    adc r23,r1
    jmp spy_data_read

/* $BF87/$BFD2 fold the floor using CMP/BMI, then repeated SBC/BPL.
 * Their ROL loop's CPY clears carry on each continuing iteration, so
 * out-of-range remainders >=8 produce zero instead of a wrapped bit mask. */
.Lstair_location:
    mov r18,r17
    subi r18,35
    brmi .Lfloor_ready
    mov r17,r18
.Lfloor_ready:
    ldi r18,255
.Ldivide:
    inc r18
    subi r17,8
    brpl .Ldivide
    subi r17,lo8(-8)
    mov r12,r18
    clr r13
    cpi r17,8
    brsh .Llocation_return
    ldi r18,1
    tst r17
    breq .Lmask_ready
.Lshift:
    lsl r18
    dec r17
    brne .Lshift
.Lmask_ready:
    mov r13,r18
.Llocation_return:
    ret
.Lstair_address:
    ldi r22,lo8(0x05a0)
    ldi r23,hi8(0x05a0)
    add r22,r12
    adc r23,r1
    ret
.Lstair_toggle:
    ZGET r17,0x0d
    rcall .Lstair_location
    ZSET 0x0d,r13
    rcall .Lstair_address
    call spy_data_read
    mov r20,r24
    and r24,r13
    breq .Lset_stair
    mov r18,r13
    com r18
    ZSET 0x0d,r18
    and r20,r18
    rjmp .Lstair_write
.Lset_stair:
    or r20,r13
.Lstair_write:
    call spy_data_write
    mov r22,r20
    rjmp .Lok
.Lstair_read:
    mov r17,r20
    ZSET 0x8c,r17
    rcall .Lstair_location
    ZSET 0x8c,r13
    rcall .Lstair_address
    call spy_data_read
    and r24,r13
    ldi r22,0
    breq .Lquery_ready
    ldi r22,1
.Lquery_ready:
    ZSET 0x8c,r22
    rjmp .Lok
.Ladjacent:
    ZSET 0x0d,r1
    ZGET r18,0x24
    ZGET r19,0x44
    cp r18,r19
    MJEQ .Lok
    ZGET r18,0x22
    ZGET r19,0x42
    cp r18,r19
    SJNE .Lok
    ZGET r18,0x23
    ZGET r19,0x43
    cp r18,r19
    SJNE .Lok
    ldi r18,255
    ZSET 0x0d,r18
    rjmp .Lok
.Laction:
    ZGET r18,0x8d
    mov r19,r18
    subi r19,28
    SJPL .Lok
    rjmp .Laction_target
.Laction_two:
    ldi r18,2
    rjmp .Laction_target
.Laction_one:
    ldi r18,1
.Laction_target:
    ZGET r19,0x8c
    tst r19
    breq .Laction_upper
    ZGET r19,0x57
    tst r19
    SJNE .Lok
    ZSET 0x57,r18
    rjmp .Lok
.Laction_upper:
    ZGET r19,0x37
    tst r19
    SJNE .Lok
    ZSET 0x37,r18
    rjmp .Lok
