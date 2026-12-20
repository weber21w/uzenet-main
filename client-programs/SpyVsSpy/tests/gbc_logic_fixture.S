/* Native AVR comparison of original-ROM routine vectors. */
#include <avr/io.h>
#include "../data/gbc/logic/vectors.inc"
.macro FAIL_NE
    breq .Lpass\@
    rjmp gbc_test_failure
.Lpass\@:
.endm
.section .bss
.global gbc_test_case,gbc_test_offset,gbc_test_kind
gbc_test_case: .skip 2
gbc_test_offset: .skip 1
gbc_test_kind: .skip 1
.section .progmem.gbc_vectors,"a",@progbits
input_vectors: .incbin "../data/gbc/logic/input-vectors.bin"
pad_vectors: .incbin "../data/gbc/logic/pad-vectors.bin"
walk_vectors: .incbin "../data/gbc/logic/walk-vectors.bin"
.section .text.main,"ax",@progbits
.global main,gbc_test_done,gbc_test_failure
main:
    cli
    ldi r18,3
    sts gbc_test_kind,r18
    ldi r30,lo8(pad_vectors)
    ldi r31,hi8(pad_vectors)
    clr r12
    clr r13
.Lpad_vector:
    lpm r24,Z+
    lpm r25,Z+
    lpm r10,Z+
    movw r14,r30
    call gbc_pad_to_source
    cp r24,r10
    FAIL_NE
    movw r30,r14
    ldi r18,1
    add r12,r18
    adc r13,r1
    ldi r18,lo8(GBC_PAD_VECTORS)
    cp r12,r18
    ldi r18,hi8(GBC_PAD_VECTORS)
    cpc r13,r18
    brlo .Lpad_vector
    ldi r18,1
    sts gbc_test_kind,r18
    ldi r30,lo8(input_vectors)
    ldi r31,hi8(input_vectors)
    clr r12
    clr r13
.Linput_vector:
    lpm r24,Z+
    lpm r18,Z+
    sts gbc_held,r18
    lpm r10,Z+
    lpm r11,Z+
    lpm r9,Z+
    movw r14,r30
    clr r22
    sts gbc_reset,r1
    call gbc_input_update
    lds r18,gbc_held
    cp r18,r10
    FAIL_NE
    lds r18,gbc_pressed
    cp r18,r11
    FAIL_NE
    lds r18,gbc_reset
    cp r18,r9
    FAIL_NE
    movw r30,r14
    ldi r18,1
    add r12,r18
    adc r13,r1
    ldi r18,lo8(GBC_INPUT_VECTORS)
    cp r12,r18
    ldi r18,hi8(GBC_INPUT_VECTORS)
    cpc r13,r18
    brlo .Linput_vector
    ldi r18,2
    sts gbc_test_kind,r18
    ldi r30,lo8(walk_vectors)
    ldi r31,hi8(walk_vectors)
    clr r12
    clr r13
.Lwalk_vector:
    ldi r26,lo8(gbc_actors)
    ldi r27,hi8(gbc_actors)
    ldi r18,64
.Lcopy_actor:
    lpm r19,Z+
    st X+,r19
    dec r18
    brne .Lcopy_actor
    movw r14,r30
    ldi r28,lo8(gbc_actors)
    ldi r29,hi8(gbc_actors)
    sts gbc_logic_fault,r1
    call gbc_walk_tail
    call gbc_animation_update
    call gbc_graphics_update
    movw r30,r14
    ldi r26,lo8(gbc_actors)
    ldi r27,hi8(gbc_actors)
    clr r20
.Lcompare_actor:
    lpm r18,Z+
    ld r19,X+
    cp r18,r19
    FAIL_NE
    inc r20
    cpi r20,64
    brlo .Lcompare_actor
    lds r18,gbc_logic_fault
    tst r18
    FAIL_NE
    ldi r18,1
    add r12,r18
    adc r13,r1
    ldi r18,lo8(GBC_WALK_VECTORS)
    cp r12,r18
    ldi r18,hi8(GBC_WALK_VECTORS)
    cpc r13,r18
    brlo .Lwalk_vector
    sts gbc_test_kind,r1
gbc_test_done:
    rjmp gbc_test_done
gbc_test_failure:
    sts gbc_test_case,r12
    sts gbc_test_case+1,r13
    sts gbc_test_offset,r20
    rjmp gbc_test_failure
