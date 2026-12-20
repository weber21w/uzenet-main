/* Original computer-player engine $F212..$F9DD, native AVR assembly.
 * Loaded ZP r25:r24, actor r22=$00/$20, status r24, query byte r22.
 * r2-r17/Y preserved, r1=0. r17/r12 retain logical A/Y inside helpers.
 * No ROM opcodes execute. Typed source-pointer dispatch selects native code.
 * Full source-work/NMI scheduling and enclosing-loop integration remain work.
 */
#include "source_abi.h"
#include "state_access.h"
.macro IPUBLIC name,target
.section .text.\name,"ax",@progbits
.global \name
\name:
    SENTER
    mov r16,r22
    mov r12,r20
    ldi r17,0xa5
    call \target
    mov r22,r17
    SLEAVE
.endm
.macro AGET reg,offset
    SPY_STATE_PTR r26,r27,\offset
    add r26,r16
    adc r27,r1
    ld \reg,X
.endm
.macro ASET offset,reg
    SPY_STATE_PTR r26,r27,\offset
    add r26,r16
    adc r27,r1
    st X,\reg
.endm
.macro OTHER reg,offset
    mov r18,r16
    ldi r19,32
    eor r18,r19
    SPY_STATE_PTR r26,r27,\offset
    add r26,r18
    adc r27,r1
    ld \reg,X
.endm
.macro READ base,index
    ldi r22,lo8(\base)
    ldi r23,hi8(\base)
    add r22,\index
    adc r23,r1
    call spy_data_read
    mov r17,r24
.endm
.macro GUARD
    tst r24
    breq .Lguard_ok\@
    ret
.Lguard_ok\@:
.endm
.macro ICALLTO name
    SCALL \name
    GUARD
    mov r17,r22
.endm
.macro ACALL name
    movw r24,r14
    mov r22,r16
    call \name
    GUARD
    mov r17,r22
.endm
.macro JEQ target
    brne .Lskip\@
    jmp \target
.Lskip\@:
.endm
.macro JNE target
    breq .Lskip\@
    jmp \target
.Lskip\@:
.endm
IPUBLIC spy_ai_both_f212,.Lf212
IPUBLIC spy_ai_actor_f21d,.Lf21d
IPUBLIC spy_ai_dispatch_f277,.Lf277
IPUBLIC spy_ai_shared_dispatch_f2c2,.Lf277
IPUBLIC spy_ai_route_f2da,.Lf2da
IPUBLIC spy_ai_phase_f313,.Lf313
IPUBLIC spy_ai_floor_route_f31d,.Lf31d
IPUBLIC spy_ai_rotate_f339,.Lf339
IPUBLIC spy_ai_reverse_f35a,.Lf35a
IPUBLIC spy_ai_exit_route_f368,.Lf368
IPUBLIC spy_ai_object_query_f3d1,.Lf3d1
IPUBLIC spy_ai_stairs_route_f3e1,.Lf3e1
IPUBLIC spy_ai_stairs_query_f3fe,.Lf3fe
IPUBLIC spy_ai_visit_f412,.Lf41f
IPUBLIC spy_ai_visit_clear_f416,.Lf416
IPUBLIC spy_ai_visit_slot_f41f,.Lf41f
IPUBLIC spy_ai_room_index_f442,.Lf442
IPUBLIC spy_ai_select_object_f452,.Lf452
IPUBLIC spy_ai_next_object_f48f,.Lf48f
IPUBLIC spy_ai_first_object_f493,.Lf493
IPUBLIC spy_ai_choose_f4ce,.Lf4ce
IPUBLIC spy_ai_wait_f54c,.Lf54c
IPUBLIC spy_ai_item_f557,.Lf557
IPUBLIC spy_ai_object_f574,.Lf574
IPUBLIC spy_ai_move_f594,.Lf594
IPUBLIC spy_ai_axis_f5ab,.Lf5ab
IPUBLIC spy_ai_arrive_f5dd,.Lf5dd
IPUBLIC spy_ai_door_f6b3,.Lf6b3
IPUBLIC spy_ai_edge_f6f1,.Lf6f1
IPUBLIC spy_ai_center_f701,.Lf701
IPUBLIC spy_ai_stairs_f716,.Lf716
IPUBLIC spy_ai_other_expired_f724,.Lf724
IPUBLIC spy_ai_use_f751,.Lf751
IPUBLIC spy_ai_stair_use_f75c,.Lf75c
IPUBLIC spy_ai_scan_f77e,.Lf77e
IPUBLIC spy_ai_documents_f7b1,.Lf7b1
IPUBLIC spy_ai_patience_f7c4,.Lf7c4
IPUBLIC spy_ai_chase_f7ea,.Lf7ea
IPUBLIC spy_ai_avoid_f811,.Lf811
IPUBLIC spy_ai_copy_route_f8a4,.Lf8a4
IPUBLIC spy_ai_shared_move_f8b6,.Lf8b6
IPUBLIC spy_ai_shared_arrive_f8c0,.Lf8c0
IPUBLIC spy_ai_toggle_axis_f9ab,.Lf9ab
IPUBLIC spy_ai_idle_f9b5,.Lok
IPUBLIC spy_ai_attack_wait_f9b6,.Lf9b6
.section .text.spy_ai_other_f804,"ax",@progbits
.global spy_ai_other_f804
spy_ai_other_f804:
    SENTER
    mov r16,r22
    call .Lf804
    mov r22,r12
    clr r24
    SLEAVE
.section .text.spy_ai_avoid_direction_f86c,"ax",@progbits
.global spy_ai_avoid_direction_f86c
spy_ai_avoid_direction_f86c:
    SENTER
    mov r12,r22         /* Raw source Y; this query does not use actor X. */
    mov r17,r20         /* Raw source A. */
    call .Lf86c
    mov r22,r17
    SLEAVE

.section .text.spy_ai_engine,"ax",@progbits
.Lf212:
    clr r16
    call .Lf21d
    GUARD
    ldi r16,32
.Lf21d:
    AGET r17,0x41a
    tst r17
    JNE .Lok
    AGET r17,0x37
    tst r17
    JNE .Lok
    AGET r17,0x1d
    sbrs r17,1
    rjmp .Lf233
    ldi r17,1
    ASET 0x421,r17
.Lf233:
    AGET r17,0x1d
    andi r17,0x81
    cpi r17,0x81
    JNE .Lok
    ZGET r17,0x8b
    tst r17
    JNE .Lf297
    AGET r17,0x421
    tst r17
    breq .Lf25b
    ldi r17,1
    ASET 0x425,r17
    clr r17
    ASET 0x42a,r17
    ASET 0x421,r17
    AGET r18,0x416
    inc r18
    ASET 0x416,r18
    ldi r17,6
    rjmp .Lf25e
.Lf25b:
    AGET r17,0x41b
.Lf25e:
    ldi r22,lo8(0xf27b)
    ldi r23,hi8(0xf27b)
    rjmp .Ldispatch_load
.Lf297:
    AGET r17,0x421
    tst r17
    brne .Lf2a6
    ldi r17,1
    ASET 0x421,r17
    clr r17
    rjmp .Lf2a9
.Lf2a6:
    AGET r17,0x41c
.Lf2a9:
    ldi r22,lo8(0xf2c6)
    ldi r23,hi8(0xf2c6)
.Ldispatch_load:
    lsl r17
    ZSET 0x60,r17
    add r22,r17
    adc r23,r1
    call spy_data_read
    ZSET 0x5e,r24
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    call spy_data_read
    ZSET 0x5f,r24
.Lf277:
    ZGET r22,0x5e
    ZGET r23,0x5f
    ldi r30,lo8(.Ldispatch_table)
    ldi r31,hi8(.Ldispatch_table)
    ldi r18,22
.Ldispatch_find:
    lpm r19,Z+
    lpm r20,Z+
    cp r22,r19
    cpc r23,r20
    breq .Ldispatch_native
    adiw r30,2
    dec r18
    brne .Ldispatch_find
    ldi r24,1
    ret
.Ldispatch_native:
    lpm r18,Z+
    lpm r19,Z
    movw r30,r18
    icall
    ret

/* $F2DA..$F4CD: navigation, live room queries and visited slots. */
.Lf2da:
    call .Lf339
    GUARD
    call .Lf368
    GUARD
    call .Lf31d
    GUARD
    ZGET r17,0xe5
    cpi r17,15
    JNE .Lok
    ZGET r18,0x5d
    READ 0xcba7,r18
    ZSET 0x95,r17
    call .Lf442
    GUARD
    DREAD 0x057e
    mov r17,r24
    ZGET r18,0x95
    cp r17,r18
    JNE .Lok
    ldi r17,106
    ASET 0x414,r17
    ldi r17,64
    ASET 0x415,r17
    ldi r17,15
    ASET 0x413,r17
    clr r17
    ASET 0x424,r17
    jmp .Lok
.Lf313:
    ZGET r18,0xe9
    inc r18
    ZSET 0xe9,r18
    ZGET r17,0x84
    add r17,r18
    andi r17,1
    jmp .Lok
.Lf31d:
    ZGET r17,0x90
    cpi r17,4
    breq .Lf335
    AGET r17,0x416
    cpi r17,18
    brpl .Lf331
    AGET r17,0x24
    tst r17
    JEQ .Lok
    rjmp .Lf335
.Lf331:
    AGET r17,0x24
    tst r17
    JNE .Lok
.Lf335:
    rjmp .Lf3e1
.Lf339:
    AGET r17,0x416
    cpi r17,7
    JEQ .Lok
    cpi r17,8
    JEQ .Lok
    call .Lf313
    tst r17
    JEQ .Lok
    AGET r13,0x417
    READ 0xf356,r13
    ASET 0x417,r17
    jmp .Lok
.Lf35a:
    AGET r13,0x417
    READ 0xf364,r13
    ASET 0x417,r17
    jmp .Lok
.Lf368:
    clr r17
    ASET 0x414,r17
    ZSET 0x90,r17
.Lf36f:
    AGET r13,0x417
    lsl r13
    lsl r13
    ZGET r18,0x90
    add r13,r18
    READ 0xf3b1,r13
    ZSET 0x94,r17
    mov r13,r17
    READ 0xf3cd,r13
    ZSET 0x10,r17
    call .Lf3d1
    GUARD
    tst r17
    brne .Lf394
    ZGET r18,0x90
    inc r18
    ZSET 0x90,r18
    cpi r17,4            /* Original compares query A, not the counter. */
    JEQ .Lok
    ZGET r17,0x90
    rjmp .Lf36f
.Lf394:
    ZGET r17,0x94
    ASET 0x417,r17
    mov r13,r17
    lsl r13
    add r13,r17
    READ 0xf3c1,r13
    ASET 0x414,r17
    READ 0xf3c2,r13
    ASET 0x415,r17
    READ 0xf3c3,r13
    ASET 0x413,r17
    jmp .Lok
.Lroom_args:
    AGET r17,0x22
    ZSET 0x0d,r17
    AGET r17,0x23
    ZSET 0x0e,r17
    AGET r17,0x24
    ZSET 0x0f,r17
    ret
.Lf3d1:
    call .Lroom_args
    ICALLTO spy_room_query_cbc9
    ret
.Lf3e1:
    call .Lf3fe
    GUARD
    tst r17
    JEQ .Lok
    ldi r17,128
    ASET 0x414,r17
    ldi r17,64
    ASET 0x415,r17
    ldi r17,14
    ASET 0x413,r17
    clr r17
    ASET 0x424,r17
    jmp .Lok
.Lf3fe:
    AGET r17,0x24
    tst r17
    ldi r17,14
    breq .Lf40e
    ldi r17,15
.Lf40e:
    ZSET 0x10,r17
    rjmp .Lf3d1
.Lf416:
    call .Lf41f
    GUARD
    clr r17
    mov r20,r17
    ldi r22,lo8(0x0513)
    ldi r23,hi8(0x0513)
    add r22,r12
    adc r23,r1
    call spy_data_write
    clr r24
    ret
.Lf41f:
    call .Lf442
    GUARD
    DREAD 0x057e
    mov r17,r24
    cpi r17,35
    brmi .Lf42f
    subi r17,35
    mov r20,r17
    DWRITE 0x057e
.Lf42f:
    mov r12,r17
    tst r16
    breq .Lf43e
    subi r17,lo8(-35)
    mov r12,r17
.Lf43e:
    READ 0x0513,r12
    jmp .Lok
.Lf442:
    call .Lroom_args
    ICALLTO spy_room_index_c9ae
    AGET r18,0x24
    tst r18
    brne .Lindex_has_floor
    clr r17             /* Source C9AE returns the zero floor byte here. */
.Lindex_has_floor:
    jmp .Lok
.Lf452:
    AGET r17,0x425
    ZSET 0x10,r17
    call .Lf3d1
    GUARD
    tst r17
    brne .Lf471
    call .Lf48f
    AGET r17,0x425
    cpi r17,11
    brmi .Lf452
    clr r17
    ASET 0x425,r17
    jmp .Lok
.Lf471:
    AGET r13,0x425
    lsl r13
    lsl r13
    READ 0xf4a6,r13
    ASET 0x414,r17
    READ 0xf4a7,r13
    ASET 0x415,r17
    READ 0xf4a8,r13
    ASET 0x413,r17
    READ 0xf4a9,r13
    ASET 0x424,r17
.Lf48f:
    AGET r18,0x425
    inc r18
    ASET 0x425,r18
    jmp .Lok
.Lf493:
    ldi r17,1
    ZSET 0x10,r17
.Lf497:
    cpi r17,10          /* Original tests returned A, not $10. */
    JEQ .Lok
    call .Lf3d1
    GUARD
    tst r17
    JNE .Lok
    ZGET r18,0x10
    inc r18
    ZSET 0x10,r18
    rjmp .Lf497

/* Remaining decision/state handlers follow their original source addresses. */
.Lf4ce:
    AGET r18,0x423
    inc r18
    ASET 0x423,r18
    mov r17,r18
    cpi r17,1
    breq .Lf4de
    ldi r17,13
    rjmp .Lset_state
.Lf4de:
    AGET r17,0x1d
    andi r17,8
    breq .Lf4ea
    clr r17
    rjmp .Lset_state
.Lf4ea:
    AGET r17,0x416
    cpi r17,36
    brmi .Lf4f6
    clr r17
    ASET 0x416,r17
.Lf4f6:
    cpi r17,2
    breq .Lf506
    cpi r17,12
    breq .Lf506
    cpi r17,18
    breq .Lf506
    cpi r17,25
    brne .Lf50f
.Lf506:
    AGET r18,0x416
    inc r18
    ASET 0x416,r18
    ldi r17,1
    rjmp .Lset_state
.Lf50f:
    call .Lf41f
    GUARD
    tst r17
    breq .Lf51a
    ldi r17,3
    rjmp .Lset_state
.Lf51a:
    OTHER r17,0x1d
    andi r17,4
    brne .Lf53d
    AGET r17,0x416
    cpi r17,4
    breq .Lf537
    cpi r17,13
    brne .Lf53d
.Lf537:
    ldi r17,11
    rjmp .Lset_state
.Lf53d:
    call .Lf2da
    GUARD
    ldi r17,4
    rjmp .Lset_state
.Lf54c:
    ldi r17,10
    ASET 0x41a,r17
    ldi r17,6
    rjmp .Lset_state
.Lf557:
    ldi r17,11
    ASET 0x41a,r17
    AGET r17,0x2a
    cpi r17,1
    breq .Lf568
    ldi r17,6
    rjmp .Lset_state
.Lf568:
    ZGET r17,0xe5
    ASET 0x41e,r17
    ldi r17,12
    rjmp .Lset_state
.Lf574:
    call .Lf452
    GUARD
    AGET r17,0x425
    tst r17
    breq .Lf588
    cpi r17,11
    breq .Lf588
    ldi r17,4
    rjmp .Lset_state
.Lf588:
    call .Lf2da
    GUARD
    call .Lf416
    GUARD
    ldi r17,4
    rjmp .Lset_state
.Lf594:
    AGET r17,0x1e
    AGET r18,0x414
    cp r17,r18
    brne .Lf5a2
    AGET r17,0x1f
    AGET r18,0x415
    cp r17,r18
    breq .Lf5a5
.Lf5a2:
    call .Lf5ab
    GUARD
.Lf5a5:
    ldi r17,5
    rjmp .Lset_state
.Lf5ab:
    AGET r17,0x424
    tst r17
    brne .Lf5bc
    AGET r17,0x1e
    AGET r18,0x414
    cp r17,r18
    brpl .Lf5cb
    ldi r17,1
    rjmp .Lset_request
.Lf5cb:
    ldi r17,2
    rjmp .Lset_request
.Lf5bc:
    AGET r17,0x1f
    AGET r18,0x415
    cp r17,r18
    brpl .Lf5d7
    ldi r17,3
    rjmp .Lset_request
.Lf5d7:
    ldi r17,4
    rjmp .Lset_request
.Lf5dd:
    AGET r17,0x42a
    andi r17,1
    breq .Lf5f7
    ldi r17,1
    ASET 0x425,r17
    clr r17
    ASET 0x42a,r17
    AGET r18,0x416
    inc r18
    ASET 0x416,r18
    ldi r17,6
    rjmp .Lset_state
.Lf5f7:
    AGET r17,0x1e
    AGET r18,0x414
    cp r17,r18
    breq .Lf608
    AGET r17,0x1f
    AGET r18,0x415
    cp r17,r18
    brne .Lf615
    clr r17
    ASET 0x424,r17
    rjmp .Lf615
.Lf608:
    ldi r17,1
    ASET 0x424,r17
.Lf615:
    AGET r17,0x413
    tst r17
    JNE .Lf653
    AGET r17,0x1e
    cpi r17,106
    JNE .Lf653
    AGET r17,0x1f
    cpi r17,90
    JNE .Lf653
    OTHER r17,0x1d
    andi r17,4
    brne .Lf642
    AGET r17,0x416
    cpi r17,8
    brne .Lf642
    call .Lf35a
.Lf642:
    AGET r17,0x2a
    cpi r17,9
    brmi .Lf64d
    ldi r17,5
    ASET 0x41a,r17
.Lf64d:
    clr r17
    rjmp .Lset_state
.Lf653:
    AGET r17,0x32
    tst r17
    breq .Lf66a
    call .Lbit
    GUARD
    inc r17
    AGET r18,0x413
    cp r17,r18
    brne .Lf66a
    ldi r17,2
    rjmp .Lset_state
.Lf66a:
    AGET r17,0x33
    andi r17,1
    breq .Lf681
    call .Lbit
    GUARD
    subi r17,lo8(-9)
    AGET r18,0x413
    cp r17,r18
    brne .Lf681
    ldi r17,2
    rjmp .Lset_state
.Lf681:
    AGET r17,0x413
    cpi r17,15
    brne .Lf693
    ACALL spy_exit_rectangle_e74b
    tst r17
    breq .Lf693
    ldi r17,9
    rjmp .Lset_state
.Lf693:
    AGET r17,0x33
    andi r17,0x1e
    breq .Lf6d0
    AGET r17,0x33
    call .Lbit
    GUARD
    subi r17,lo8(-9)
    AGET r18,0x413
    cp r17,r18
    JNE .Lf6ca
    AGET r17,0x416
    cpi r17,7
    brne .Lf6b3
    ldi r17,8
    rjmp .Lset_state
.Lf6b3:
    AGET r17,0x25
    ZSET 0x11,r17
    call .Lf6f1
    GUARD
    DREAD 0x059f
    mov r20,r24
    ICALLTO spy_room_door_8d3d
    tst r17
    brne .Lf6ca
    ldi r17,9
    rjmp .Lset_state
.Lf6ca:
    ldi r17,4
    rjmp .Lset_state
.Lf6d0:
    AGET r17,0x413
    cpi r17,14
    brne .Lf6ee
    AGET r17,0x24
    tst r17
    brne .Lf6e2
    ACALL spy_floor_down_gate_e408
    ZGET r17,0x8c
    tst r17
    breq .Lf6ee
.Lf6e2:
    AGET r17,0x1f
    cpi r17,69
    brpl .Lf6ee
    ldi r17,10
    rjmp .Lset_state
.Lf6ee:
    rjmp .Lf594
.Lf6f1:
    call .Lroom_args
    ICALLTO spy_room_edge_c9cb
    ret
.Lbit:
    mov r20,r17
    ICALLTO spy_object_bit_e041
    ret
.Lf701:
    ldi r17,106
    ASET 0x414,r17
    ldi r17,90
    ASET 0x415,r17
    clr r17
    ASET 0x413,r17
    ldi r17,4
    rjmp .Lset_state
.Lf716:
    ldi r17,8
    ASET 0x41a,r17
    AGET r18,0x416
    inc r18
    ASET 0x416,r18
    ldi r17,2
    rjmp .Lset_state
.Lf724:
    OTHER r17,0x1d
    andi r17,4
    breq .Lf73f
    AGET r18,0x416
    inc r18
    ASET 0x416,r18
    ldi r17,5
    rjmp .Lset_state
.Lf73f:
    call .Lf6b3
    GUARD
    cpi r17,4
    brne .Lf74b
    ldi r17,5
    ASET 0x41a,r17
.Lf74b:
    ldi r17,7
    rjmp .Lset_state
.Lf751:
    ldi r17,5
    ASET 0x41a,r17
    ldi r17,4
    rjmp .Lset_state
.Lf75c:
    call .Lf442
    GUARD
    DREAD 0x057e
    mov r20,r24
    ICALLTO spy_stair_read_bfd2
    tst r17
    brne .Lf778
    ldi r17,5
    ASET 0x41a,r17
.Lf778:
    ldi r17,4
    rjmp .Lset_state
.Lf77e:
    call .Lf493
    GUARD
    tst r17
    breq .Lf79e
    AGET r17,0x2a
    cpi r17,1
    breq .Lf79e
    AGET r17,0x425
    ZSET 0x10,r17
    dec r17
    ZSET 0x10,r17
    mov r13,r17
    READ 0xf7a7,r13
    ASET 0x41a,r17
    ldi r17,3
    rjmp .Lset_state
.Lf79e:
    AGET r18,0x416
    inc r18
    ASET 0x416,r18
    clr r17
    rjmp .Lset_state
.Lf7b1:
    AGET r17,0x41e
    ZGET r18,0xe5
    cp r17,r18
    brne .Lf7be
    ldi r17,5
    ASET 0x41a,r17
.Lf7be:
    ldi r17,6
    rjmp .Lset_state
.Lf7c4:
    AGET r18,0x423
    inc r18
    ASET 0x423,r18
    ZGET r13,0x5d
    READ 0xf7dc,r13
    AGET r18,0x423
    cp r17,r18
    brne .Lf7e4
    clr r17
    ASET 0x423,r17
    rjmp .Lset_state
.Lf7e4:
    ldi r17,13
    rjmp .Lset_state
.Lf804:
    mov r12,r16
    ldi r18,32
    eor r12,r18
    ret
.Lf7ea:
    call .Lf804
    READ 0x1e,r12
    ASET 0x414,r17
    READ 0x1f,r12
    ASET 0x415,r17
    ldi r17,16
    ASET 0x413,r17
    ldi r17,4
    rjmp .Lset_shared
.Lf811:
    AGET r17,0x1d
    andi r17,2
    JNE .Lf866
    call .Lf804
    READ 0x1d,r12
    andi r17,2
    JNE .Lf866
    AGET r17,0x38
    cpi r17,5
    SJMI .Lf866
    READ 0x25,r12
    andi r17,15
    ZSET 0x8f,r17
    AGET r17,0x25
    andi r17,15
    ZGET r18,0x8f
    clr r12
    cp r17,r18
    brne .Lf83a
    inc r12
.Lf83a:
    call .Lf86c
    mov r13,r17
    lsl r13
    lsl r13
    READ 0xf894,r13
    ASET 0x414,r17
    READ 0xf895,r13
    ASET 0x415,r17
    READ 0xf896,r13
    ASET 0x413,r17
    READ 0xf897,r13
    ASET 0x424,r17
    ldi r17,4
    rjmp .Lset_shared
.Lf866:
    ldi r17,3
    rjmp .Lset_shared
.Lf86c:
    ldi r22,lo8(0xf88c)
    ldi r23,hi8(0xf88c)
    cpi r17,1
    breq .Lf870
    subi r22,lo8(-2)
    sbci r23,hi8(-2)
    cpi r17,2
    breq .Lf870
    subi r22,lo8(-2)
    sbci r23,hi8(-2)
    cpi r17,4
    breq .Lf870
    subi r22,lo8(-2)
    sbci r23,hi8(-2)
    cpi r17,8
    JNE .Lok
.Lf870:
    add r22,r12
    adc r23,r1
    call spy_data_read
    mov r17,r24
    jmp .Lok
.Lf8a4:
    call .Lf804
    READ 0x0417,r12
    ASET 0x417,r17
    call .Lf2da
    GUARD
    ldi r17,4
    rjmp .Lset_shared
.Lf8b6:
    call .Lf594
    GUARD
    AGET r17,0x41b
    rjmp .Lset_shared
.Lf8c0:
    AGET r17,0x413
    cpi r17,17
    brne .Lf8da
    AGET r17,0x33
    andi r17,0x1e
    breq .Lf8da
    call .Lf6b3
    GUARD
    cpi r17,4
    breq .Lf8da
    ldi r17,5
    rjmp .Lset_request
.Lf8da:
    AGET r17,0x32
    AGET r18,0x33
    or r17,r18
    andi r17,1
    breq .Lf8e7
    clr r17
    ASET 0x424,r17
.Lf8e7:
    AGET r17,0x420
    andi r17,16
    breq .Lf8f7
    call .Lf9ab
    ldi r17,4
    rjmp .Lset_shared
.Lf8f7:
    AGET r17,0x424
    tst r17
    breq .Lf920
    AGET r17,0x1f
    AGET r18,0x415
    cp r17,r18
    breq .Lf90b
    inc r17
    cp r17,r18
    JNE .Lf96b
.Lf90b:
    AGET r17,0x1e
    AGET r18,0x414
    cp r17,r18
    JEQ .Lf91a
    inc r17
    cp r17,r18
    JNE .Lf93e
    rjmp .Lf91a
.Lf920:
    AGET r17,0x1e
    AGET r18,0x414
    cp r17,r18
    breq .Lf92f
    inc r17
    cp r17,r18
    JNE .Lf96b
.Lf92f:
    AGET r17,0x1f
    AGET r18,0x415
    cp r17,r18
    JNE .Lf93e
    inc r17
    cp r17,r18
    JEQ .Lf91a
.Lf93e:
    AGET r17,0x413
    cpi r17,16
    breq .Lf94b
    call .Lf9ab
    rjmp .Lf948
.Lf94b:
    call .Lnear_other
    GUARD
    ZGET r18,0x8d
    andi r18,1
    brne .Lf965
    call .Lf9ab
.Lf948:
    rjmp .Lf8b6
.Lf965:
    ldi r17,9
    rjmp .Lset_shared
.Lf91a:
    clr r17
    rjmp .Lset_shared
.Lf96b:
    AGET r17,0x413
    cpi r17,16
    brne .Lf981
    call .Lf804
    READ 0x1e,r12
    ASET 0x414,r17
    READ 0x1f,r12
    ASET 0x415,r17
.Lf981:
    AGET r17,0x413
    cpi r17,16
    JNE .Lf8b6
    call .Lnear_other
    GUARD
    ZGET r18,0x8d
    andi r18,1
    JEQ .Lf8b6
    rjmp .Lf965
.Lnear_other:
    ldi r17,4
    ZSET 0x8c,r17
    ZSET 0x8d,r1
    ICALLTO spy_combat_reach_a709
    ZGET r17,0x8d
    andi r17,2
    breq .Lnear_return
    ICALLTO spy_combat_vertical_a6eb
.Lnear_return:
    clr r24
    ret
.Lf9ab:
    AGET r17,0x424
    ldi r18,1
    eor r17,r18
    andi r17,1
    ASET 0x424,r17
    jmp .Lok
.Lf9b6:
    AGET r17,0x41d
    AGET r18,0x41d
    inc r18
    ASET 0x41d,r18
    cpi r17,10
    brpl .Lf9d3
    ZGET r18,0x84
    inc r18
    ZSET 0x84,r18
    mov r17,r18
    andi r17,1
    JEQ .Lok
    ldi r17,5
    ASET 0x41a,r17
    rjmp .Lset_shared
.Lf9d3:
    clr r17
    ASET 0x41d,r17
    ldi r17,1
    rjmp .Lset_shared
.Lset_request:
    ASET 0x41a,r17
    jmp .Lok
.Lset_state:
    ASET 0x41b,r17
    jmp .Lok
.Lset_shared:
    ASET 0x41c,r17
.Lok:
    clr r24
    ret

.section .progmem.spy_ai_dispatch,"a",@progbits
.Ldispatch_table:
    .word 0xf4ce,pm(.Lf4ce),0xf54c,pm(.Lf54c),0xf557,pm(.Lf557),0xf574,pm(.Lf574)
    .word 0xf594,pm(.Lf594),0xf5dd,pm(.Lf5dd),0xf701,pm(.Lf701),0xf716,pm(.Lf716)
    .word 0xf724,pm(.Lf724),0xf751,pm(.Lf751),0xf75c,pm(.Lf75c),0xf77e,pm(.Lf77e)
    .word 0xf7b1,pm(.Lf7b1),0xf7c4,pm(.Lf7c4),0xf7ea,pm(.Lf7ea),0xf811,pm(.Lf811)
    .word 0xf8bf,pm(.Lok),0xf8a4,pm(.Lf8a4),0xf8b6,pm(.Lf8b6),0xf8c0,pm(.Lf8c0)
    .word 0xf9b5,pm(.Lok),0xf9b6,pm(.Lf9b6)
