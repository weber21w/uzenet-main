/* GPL-3.0-or-later. State walkers from SFA2/fifo_display/combat.S. */
#include <avr/io.h>
/* Canonical state walker. Range records are {SRAM pointer LE16, byte count}.
 * CRC-32/ISO-HDLC, same order and reset semantics as the host reference.
 * Only call-clobbered registers; no stack workspace or interrupt masking. */
.section .text.GameNetworkState,"ax",@progbits
.global GameNetworkState
.type GameNetworkState,@function
GameNetworkState:
    mov r18,r24
    ldi r30,lo8(net_state_count)
    ldi r31,hi8(net_state_count)
    lpm r21,Z
    ldi r30,lo8(net_state)
    ldi r31,hi8(net_state)
    ldi r22,255
    ldi r23,255
    ldi r24,255
    ldi r25,255
.Lstate_range:
    lpm r26,Z+
    lpm r27,Z+
    lpm r19,Z+
.Lstate_byte:
    tst r18
    breq .Lstate_hash
    st X+,r1
    rjmp .Lstate_next
.Lstate_hash:
    ld r0,X+
    eor r22,r0
    ldi r20,8
.Lstate_bit:
    lsr r25
    ror r24
    ror r23
    ror r22
    brcc .Lstate_bit_next
    ldi r18,0x20
    eor r22,r18
    ldi r18,0x83
    eor r23,r18
    ldi r18,0xb8
    eor r24,r18
    ldi r18,0xed
    eor r25,r18
.Lstate_bit_next:
    dec r20
    brne .Lstate_bit
    clr r18
.Lstate_next:
    dec r19
    brne .Lstate_byte
    dec r21
    brne .Lstate_range
    com r22
    com r23
    com r24
    com r25
    ret
.size GameNetworkState,.-GameNetworkState

.section .text.GameRollbackState,"ax",@progbits
.global GameRollbackState
.type GameRollbackState,@function
GameRollbackState:
    push r13
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    andi r24,7
    lsl r24
    mov r15,r24
    clr r14
    mov r17,r22
    ldi r30,lo8(net_state_count)
    ldi r31,hi8(net_state_count)
    lpm r16,Z
    ldi r28,lo8(net_state)
    ldi r29,hi8(net_state)
.Lsnapshot_range:
    movw r30,r28
    lpm r22,Z+
    lpm r23,Z+
    lpm r20,Z+
    mov r13,r20
    movw r28,r30
    movw r24,r14
    mov r18,r17
    call GameRollbackTransfer
    add r14,r13
    adc r15,r1
    dec r16
    brne .Lsnapshot_range
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    ret
.size GameRollbackState,.-GameRollbackState


