/* Foreground sequence/throw lookup, AVR-GCC ABI. No masking or new SRAM.
 * Scratch [176,191) belongs to these non-reentrant lookups; callers copy
 * its result to registers before returning. Selected fighters [200,236),
 * cached table line [240,256), and collision/melee scratch [0,176) survive.
 * AudioRead retains all existing SPI/raster exclusion and interrupt behavior.
 */
#include <avr/io.h>
#include "combat_scratch.h"
#define SEQUENCE_SCRATCH (walk_cache+COMBAT_SEQUENCE_OFFSET)

/* Input bit permutations: leaf routines, no stack, normal AVR-GCC ABI.
 * Host C references remain in game.h/game.c for exhaustive comparison. */
.section .text.GameController,"ax",@progbits
.global GameController
.type GameController,@function
GameController:
    mov r18,r24
    mov r19,r25
    andi r24,252
#ifdef PRIMAL_RAGE
    andi r25,240
#else
    andi r25,252
#endif
    bst r18,1
    bld r24,0
    bst r19,1
    bld r24,1
    bst r18,0
    bld r25,0
    bst r19,0
    bld r25,1
    ret
.size GameController,.-GameController

.section .text.AttackBits,"ax",@progbits
.global AttackBits
.type AttackBits,@function
AttackBits:
    andi r24,3
    bst r25,2
    bld r24,2
    bst r25,0
    bld r24,3
    bst r25,1
    bld r24,4
    bst r25,3
    bld r24,5
    ret
.size AttackBits,.-AttackBits

.section .text.DirectionBits,"ax",@progbits
.global DirectionBits
.type DirectionBits,@function
DirectionBits:
    mov r18,r24
    clr r24
    bst r18,4
    bld r24,3
    bst r18,5
    bld r24,2
    tst r22
    breq .Ldirection_forward
    bst r18,6
    bld r24,1
    bst r18,7
    bld r24,0
    ret
.Ldirection_forward:
    bst r18,6
    bld r24,0
    bst r18,7
    bld r24,1
    ret
.size DirectionBits,.-DirectionBits

#if SFA2_NET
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
#if SFA2_ROLLBACK
.section .text.GameRollbackState,"ax",@progbits
.global GameRollbackState
.type GameRollbackState,@function
GameRollbackState:
#if SFA2_ASM_NETWORK
    /* Walk ranges and bounded SPI chunks in one frame. Persistent values
     * survive AudioRead/Write once, rather than nesting a transfer wrapper
     * for each range. No extra SRAM or change in SPI ownership. */
    push r11
    push r12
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
    mov r13,r22
    ldi r30,lo8(net_state_count)
    ldi r31,hi8(net_state_count)
    lpm r11,Z
    ldi r28,lo8(net_state)
    ldi r29,hi8(net_state)
.Lsnapshot_fused_range:
    movw r30,r28
    lpm r16,Z+
    lpm r17,Z+
    lpm r12,Z+
    movw r28,r30
.Lsnapshot_fused_chunk:
    mov r18,r12
    cpi r18,33
    brlo 1f
    ldi r18,32
1:  movw r20,r16
    movw r22,r14
    sub r12,r18
    add r14,r18
    adc r15,r1
    add r16,r18
    adc r17,r1
    clr r19
    ldi r24,39
    clr r25
    tst r13
    brne .Lsnapshot_fused_read
    call AudioWrite
    rjmp .Lsnapshot_fused_next
.Lsnapshot_fused_read:
    call AudioRead
.Lsnapshot_fused_next:
    tst r12
    brne .Lsnapshot_fused_chunk
    dec r11
    brne .Lsnapshot_fused_range
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    ret
#else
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
#endif
.size GameRollbackState,.-GameRollbackState
#endif
#endif

.section .text.SequenceRead,"ax",@progbits
.global SequenceRead
.type SequenceRead,@function
SequenceRead:
    /* slot r24, offset r23:r22, destination r21:r20, count r18.
     * Tail-enter AudioRead(address r25:r22, destination, count r19:r18). */
    movw r26,r22
    ldi r19,COMBAT_SELECTED_BYTES
    mul r24,r19
    movw r30,r0
    clr r1
    subi r30,lo8(-(walk_cache+COMBAT_SELECTED_OFFSET+2))
    sbci r31,hi8(-(walk_cache+COMBAT_SELECTED_OFFSET+2))
    ld r22,Z+
    ld r23,Z+
    ld r24,Z+
    ld r25,Z
    add r22,r26
    adc r23,r27
    adc r24,r1
    adc r25,r1
    clr r19
    jmp AudioRead
.size SequenceRead,.-SequenceRead

.section .text.SequenceProfileAt,"ax",@progbits
.global SequenceProfileAt
.type SequenceProfileAt,@function
SequenceProfileAt:
    clr r23
    lsl r22
    rol r23
    lsl r22
    rol r23
    ldi r20,lo8(SEQUENCE_SCRATCH)
    ldi r21,hi8(SEQUENCE_SCRATCH)
    ldi r18,4
    call SequenceRead
    ldi r30,lo8(SEQUENCE_SCRATCH)
    ldi r31,hi8(SEQUENCE_SCRATCH)
    ld r22,Z+
    ld r23,Z+
    ld r24,Z+
    ld r25,Z
    ret
.size SequenceProfileAt,.-SequenceProfileAt

.section .text.SequenceFrameAt,"ax",@progbits
.global SequenceFrameAt
.type SequenceFrameAt,@function
SequenceFrameAt:
    /* Preserve just slot and age across the profile read. */
    push r15
    push r16
    push r17
    mov r15,r24
    movw r16,r20
    call SequenceProfileAt
    cp r16,r1
    cpc r17,r1
    breq 1f
    subi r16,1
    sbci r17,0
1:  cp r16,r24
    cpc r17,r25
    brlo 2f
    movw r16,r24
    subi r16,1
    sbci r17,0
2:  add r22,r16
    adc r23,r17
    movw r26,r22
    lsl r22
    rol r23
    lsl r22
    rol r23
    add r22,r26
    adc r23,r27
    subi r22,lo8(-COMBAT_SEQUENCE_DIRECTORY_BYTES)
    sbci r23,hi8(-COMBAT_SEQUENCE_DIRECTORY_BYTES)
    mov r24,r15
    ldi r20,lo8(SEQUENCE_SCRATCH)
    ldi r21,hi8(SEQUENCE_SCRATCH)
    ldi r18,5
    call SequenceRead
    ldi r30,lo8(SEQUENCE_SCRATCH)
    ldi r31,hi8(SEQUENCE_SCRATCH)
    /* Five-byte aggregate return uses r18..r22, padded to eight registers. */
    ld r18,Z+
    ld r19,Z+
    ld r20,Z+
    ld r21,Z+
    ld r22,Z
    pop r17
    pop r16
    pop r15
    ret
.size SequenceFrameAt,.-SequenceFrameAt

/* slot r24, zero-based age r23:r22; eight-byte return in r18..r25.
 * The profile and result reuse one scratch region. InteractionLoad/ThrowRead
 * do not call sequence helpers or retain the destination after returning. */
.section .text.ThrowAt,"ax",@progbits
.global ThrowAt
.type ThrowAt,@function
ThrowAt:
    push r16
    push r17
    movw r16,r22
    ldi r22,lo8(SEQUENCE_SCRATCH)
    ldi r23,hi8(SEQUENCE_SCRATCH)
    call InteractionLoad
    lds r24,SEQUENCE_SCRATCH+10
    lds r25,SEQUENCE_SCRATCH+11
    cp r16,r24
    cpc r17,r25
    brlo .Lthrow_index
    movw r16,r24
    subi r16,1
    sbci r17,0
.Lthrow_index:
    lsl r16
    rol r17
    lsl r16
    rol r17
    lsl r16
    rol r17
    lds r24,SEQUENCE_SCRATCH
    lds r25,SEQUENCE_SCRATCH+1
    add r24,r16
    adc r25,r17
    ldi r22,lo8(SEQUENCE_SCRATCH)
    ldi r23,hi8(SEQUENCE_SCRATCH)
    ldi r20,8
    call ThrowRead
    ldi r30,lo8(SEQUENCE_SCRATCH)
    ldi r31,hi8(SEQUENCE_SCRATCH)
    ld r18,Z+
    ld r19,Z+
    ld r20,Z+
    ld r21,Z+
    ld r22,Z+
    ld r23,Z+
    ld r24,Z+
    ld r25,Z
    pop r17
    pop r16
    ret
.size ThrowAt,.-ThrowAt

/* r25:r24 destination, r23:r20 height, r18 launch, r16 face,
 * r14 forced, r12 reaction. All call-saved argument registers stay intact. */
.section .text.ReactionInit,"ax",@progbits
.global ReactionInit
.type ReactionInit,@function
ReactionInit:
    movw r30,r24
    st Z+,r20
    st Z+,r21
    st Z+,r22
    st Z+,r23
    ldi r24,lo8(1104)
    ldi r25,hi8(1104)
    ldi r26,lo8(682)
    ldi r27,hi8(682)
    cpi r18,7
    breq .Lreaction_one
    cpi r18,10
    breq .Lreaction_two
    cpi r18,40
    breq .Lreaction_three
    cpi r18,1
    breq .Lreaction_five
    clr r18
    ldi r19,11
    cp r12,r19
    brne .Lreaction_velocity
    ldi r18,6
    rjmp .Lreaction_velocity
.Lreaction_one:
    ldi r18,1
    ldi r24,lo8(1024)
    ldi r25,hi8(1024)
    rjmp .Lreaction_slow
.Lreaction_two:
    ldi r18,2
    ldi r26,lo8(341)
    ldi r27,hi8(341)
    rjmp .Lreaction_high
.Lreaction_three:
    ldi r18,3
.Lreaction_high:
    ldi r24,lo8(1536)
    ldi r25,hi8(1536)
    rjmp .Lreaction_velocity
.Lreaction_five:
    ldi r18,5
    ldi r24,lo8(1248)
    ldi r25,hi8(1248)
.Lreaction_slow:
    ldi r26,lo8(170)
    ldi r27,hi8(170)
.Lreaction_velocity:
    st Z+,r24
    st Z+,r25
    tst r16
    breq .Lreaction_store
    com r27
    neg r26
    sbci r27,255
.Lreaction_store:
    st Z+,r26
    st Z+,r27
    st Z+,r1
    ldi r19,16
    st Z+,r19
    st Z+,r18
    st Z+,r1
    st Z+,r14
    ldi r19,2
    ldi r18,4
    cp r12,r18
    brne .Lreaction_nineteen
    ldi r19,6
    rjmp .Lreaction_script
.Lreaction_nineteen:
    ldi r18,19
    cp r12,r18
    brne .Lreaction_script
    ldi r19,9
.Lreaction_script:
    st Z,r19
    ret
.size ReactionInit,.-ReactionInit

#ifdef PRIMAL_RAGE
/* Native held/edge byte -> pad. Foreground only; no interrupt masking. */
.section .text.PrimalCpuPad,"ax",@progbits
.global PrimalCpuPad
.type PrimalCpuPad,@function
PrimalCpuPad:
    mov r18,r24
    andi r24,3
    clr r25
    bst r18,2
    bld r25,0
    bst r18,3
    bld r25,1
    bst r18,6
    bld r24,5
    bst r18,7
    bld r24,4
    lds r19,game+14
    tst r19
    breq .Lprimal_pad_right
    bst r18,4
    bld r24,7
    bst r18,5
    bld r24,6
    ret
.Lprimal_pad_right:
    bst r18,4
    bld r24,6
    bst r18,5
    bld r24,7
    ret
.size PrimalCpuPad,.-PrimalCpuPad
#endif

#ifdef PRIMAL_RAGE
/* Physical pad -> native held/edge byte. Foreground leaf, preserves IRQs. */
.section .text.PrimalNativeInput,"ax",@progbits
.global PrimalNativeInput
.type PrimalNativeInput,@function
PrimalNativeInput:
    mov r18,r24
    andi r24,3
    bst r25,0
    bld r24,2
    bst r25,1
    bld r24,3
    bst r18,5
    bld r24,6
    bst r18,4
    bld r24,7
    tst r22
    breq .Lprimal_input_right
    bst r18,7
    bld r24,4
    bst r18,6
    bld r24,5
    ret
.Lprimal_input_right:
    bst r18,6
    bld r24,4
    bst r18,7
    bld r24,5
    ret
.size PrimalNativeInput,.-PrimalNativeInput
#endif

#ifdef PRIMAL_RAGE
/* Guard eligibility, foreground only. Layout/enums are asserted by game.c. */
.section .text.PrimalGuard,"ax",@progbits
.global PrimalGuard
.type PrimalGuard,@function
PrimalGuard:
    ldi r19,10
    mul r24,r19
    sub r19,r0
    movw r30,r0
    clr r1
    subi r30,lo8(-(game+4))
    sbci r31,hi8(-(game+4))
    ld r18,Z
    ldi r24,128
    sbrc r18,0
    lsr r24
    mov r18,r22
    andi r18,192
    cp r18,r24
    brne .Lprimal_guard_false
    mov r30,r19
    ldi r31,0
    subi r30,lo8(-(game))
    sbci r31,hi8(-(game))
    ldd r18,Z+6
    tst r18
    brne .Lprimal_guard_false
    ldd r18,Z+2
    cpi r18,2
    brlo .Lprimal_guard_height
    cpi r18,10
    breq .Lprimal_guard_height
    cpi r18,6
    breq .Lprimal_guard_height
    cpi r18,13
    brne .Lprimal_guard_false
.Lprimal_guard_height:
    sbrc r22,5
    lsr r20
    andi r20,1
    ldi r24,1
    sub r24,r20
    ret
.Lprimal_guard_false:
    clr r24
    ret
.size PrimalGuard,.-PrimalGuard
#endif
