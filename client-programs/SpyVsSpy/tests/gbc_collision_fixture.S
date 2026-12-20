/* Native AVR vs original-ROM collision vectors. */
#include <avr/io.h>
#include "../data/gbc/collision/vectors.inc"
.macro FAIL_NE
    breq .Lpass\@
    rjmp gbc_collision_test_failure
.Lpass\@:
.endm
.macro NEXT count,target
    movw r30,r14
    ldi r18,1
    add r12,r18
    adc r13,r1
    ldi r18,lo8(\count)
    cp r12,r18
    ldi r18,hi8(\count)
    cpc r13,r18
    brsh .Lnext_done\@
    rjmp \target
.Lnext_done\@:
.endm
.macro START kind,table
    ldi r18,\kind
    sts gbc_collision_test_kind,r18
    ldi r30,lo8(\table)
    ldi r31,hi8(\table)
    clr r12
    clr r13
.endm
.section .bss
.global gbc_collision_test_kind,gbc_collision_test_case,gbc_collision_test_offset
gbc_collision_test_kind: .skip 1
gbc_collision_test_case: .skip 2
gbc_collision_test_offset: .skip 1
.section .progmem.gbc_collision_vectors,"a",@progbits
queries: .incbin "../data/gbc/collision/query-vectors.bin"
shapes: .incbin "../data/gbc/collision/shape-vectors.bin"
doors: .incbin "../data/gbc/collision/exit-vectors.bin"
actors: .incbin "../data/gbc/collision/actor-vectors.bin"
.section .text.main,"ax",@progbits
.global main,gbc_collision_test_done,gbc_collision_test_failure
main:
    cli
    START 1,queries
.Lquery:
    lpm r24,Z+
    lpm r22,Z+
    lpm r20,Z+
    lpm r10,Z+
    movw r14,r30
    call gbc_collision_query
    cp r18,r10
    FAIL_NE
    NEXT GBC_COLLISION_QUERIES,.Lquery
    START 2,shapes
.Lshape:
    lpm r24,Z+
    lpm r22,Z+
    lpm r18,Z+
    lpm r10,Z+
    movw r14,r30
    call gbc_collision_shape
    cp r24,r10
    FAIL_NE
    NEXT GBC_COLLISION_SHAPES,.Lshape
    START 3,doors
    ldi r28,lo8(gbc_actors)
    ldi r29,hi8(gbc_actors)
.Ldoor:
    lpm r18,Z+
    std Y+5,r18
    lpm r18,Z+
    std Y+0x12,r18
    lpm r18,Z+
    std Y+0x16,r18
    lpm r22,Z+
    lpm r10,Z+
    lpm r11,Z+
    lpm r9,Z+
    lpm r7,Z+
    lpm r8,Z+
    movw r14,r30
    call gbc_door_exit
    cp r24,r10
    FAIL_NE
    cp r22,r11
    FAIL_NE
    cp r23,r9
    FAIL_NE
    cp r18,r7
    FAIL_NE
    cp r19,r8
    FAIL_NE
    NEXT GBC_DOOR_EXITS,.Ldoor
    START 4,actors
.Lactor:
    ldi r26,lo8(gbc_actors)
    ldi r27,hi8(gbc_actors)
    ldi r18,64
.Lcopy:
    lpm r19,Z+
    st X+,r19
    dec r18
    brne .Lcopy
    movw r14,r30
    ldi r28,lo8(gbc_actors)
    ldi r29,hi8(gbc_actors)
    sts gbc_logic_fault,r1
    call gbc_collision_update
    movw r30,r14
    ldi r26,lo8(gbc_actors)
    ldi r27,hi8(gbc_actors)
    clr r20
.Lcompare:
    lpm r18,Z+
    ld r19,X+
    cp r18,r19
    FAIL_NE
    inc r20
    cpi r20,64
    brlo .Lcompare
    lds r18,gbc_logic_fault
    tst r18
    FAIL_NE
    movw r14,r30
    NEXT GBC_COLLISION_ACTORS,.Lactor
    sts gbc_collision_test_kind,r1
gbc_collision_test_done:
    rjmp gbc_collision_test_done
gbc_collision_test_failure:
    sts gbc_collision_test_case,r12
    sts gbc_collision_test_case+1,r13
    sts gbc_collision_test_offset,r20
    rjmp gbc_collision_test_failure
