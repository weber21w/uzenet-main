/* Incremental native sprite damage. X/tile/palette/flip changes damage old/new
 * boxes. Y changes conservatively damage whole affected rows, since first-eight
 * admission may expose a remote ninth sprite. Inputs are actual old/new OAM.
 */
#include "mode13_config.h"
#define WORK SPY_M13_ZP
.macro D_BREQ target
    brne .Ldskip\@
    rjmp \target
.Ldskip\@:
.endm
.macro D_BRNE target
    breq .Ldskip\@
    rjmp \target
.Ldskip\@:
.endm
.macro D_BRLO target
    brsh .Ldskip\@
    rjmp \target
.Ldskip\@:
.endm
.section .bss
.global spy_frame_damage_rows,spy_frame_admission_rows,spy_frame_admission_valid
spy_frame_damage_rows: .skip 4
spy_frame_admission_rows: .skip 4
spy_frame_admission_valid: .skip 4
.section .text.spy_frame_damage,"ax",@progbits
.global spy_frame_damage,spy_frame_damage_begin,spy_frame_row_test,spy_frame_row_valid
spy_frame_damage_begin:
    lds r18,spy_frame_damage_all
    tst r18
    breq .Lpartial
    ldi r18,255
    .irp n,0,1,2,3
    sts spy_frame_damage_rows+\n,r18
    sts spy_frame_admission_rows+\n,r18
    sts spy_frame_admission_valid+\n,r1
    .endr
    ret
.Lpartial:
    .irp n,0,1,2,3
    sts spy_frame_damage_rows+\n,r1
    sts spy_frame_admission_rows+\n,r1
    .endr
spy_frame_damage:
    .irp n,2,3,7,8,9,10,11,12,13,14,15,16,17,28,29
    push r\n
    .endr
#if SPY_FRAME_HEIGHT == 192
    ldi r26,lo8(WORK+328)
    ldi r27,hi8(WORK+328)
    .rept 8
    st X+,r1
    .endr
#endif
    clr r16
.Lchunk:
    ldi r24,1
    mov r22,r16
    ldi r23,hi8(SPY_M13_PREV_OAM)
    ldi r20,lo8(WORK+256)
    ldi r21,hi8(WORK+256)
    ldi r18,32
    clr r19
    call SpiRamReadInto
    clr r17
.Lrecord:
    ldi r26,lo8(WORK+256)
    ldi r27,hi8(WORK+256)
    add r26,r17
    adc r27,r1
    ldi r28,lo8(WORK)
    ldi r29,hi8(WORK)
    add r28,r16
    adc r29,r1
    add r28,r17
    adc r29,r1
    ld r8,X+
    ld r9,Y+
    mov r12,r8
    eor r12,r9
    .rept 2
    ld r18,X+
    ld r19,Y+
    eor r18,r19
    or r12,r18
    .endr
    ld r10,X
    ld r11,Y
    mov r18,r10
    eor r18,r11
    or r12,r18
#if SPY_FRAME_HEIGHT != 192
    mov r18,r16
    add r18,r17
    lsr r18
    lsr r18
    ldi r26,lo8(WORK+336)
    ldi r27,hi8(WORK+336)
    add r26,r18
    adc r27,r1
    st X,r8
#endif
    tst r12
    breq .Lnext
#if SPY_FRAME_HEIGHT == 192
    mov r24,r16
    add r24,r17
    call spy_frame_sprite_damage_once
#endif
    clr r13
    cp r8,r9
    breq .Lsame_y
    inc r13
.Lsame_y:
    mov r24,r8
    mov r22,r10
    clr r20
    rcall .Lbox
#if SPY_FRAME_HEIGHT == 192
    cp r8,r9
    brne .Lnew_box
    cp r10,r11
    breq .Lnext
.Lnew_box:
#endif
    mov r24,r9
    mov r22,r11
    clr r20
    rcall .Lbox
.Lnext:
    subi r17,lo8(-4)
    cpi r17,32
    D_BRLO .Lrecord
    subi r16,lo8(-32)
    D_BRNE .Lchunk
    rcall .Lrebuild_admission
    .irp n,29,28,17,16,15,14,13,12,11,10,9,8,7,3,2
    pop r\n
    .endr
    ret
/* r24=Y, r22=X, r20=whole-row flag. */
.Lbox:
.global spy_frame_damage_box
spy_frame_damage_box:
    cpi r24,231
    brlo .Lbox_visible
    ret
.Lbox_visible:
    .irp n,2,3,10,11,12
    push r\n
    .endr
    mov r18,r24
    inc r18
    cpi r18,8
    brsh .Ltop
    ldi r18,8
.Ltop:
    lsr r18
    lsr r18
    lsr r18
    mov r2,r18
    ldi r18,8
    sbrc r4,5
    ldi r18,16
    add r24,r18
    cpi r24,232
    brlo .Lbottom
    ldi r24,231
.Lbottom:
    lsr r24
    lsr r24
    lsr r24
    mov r12,r24
    clr r10
    ldi r18,31
    mov r11,r18
    tst r20
    brne .Lrow
    mov r18,r22
    subi r18,lo8(-7)
    brcs .Lright
    ldi r18,255
.Lright:
    .rept 3
    lsr r22
    lsr r18
    .endr
    mov r10,r22
    mov r11,r18
.Lrow:
    rcall .Lmark_row
    mov r3,r10
.Lcell:
#if SPY_FRAME_HEIGHT == 192
    call spy_frame_flags_read
#else
    mov r18,r2
    dec r18
    ldi r19,32
    mul r18,r19
    movw r22,r0
    clr r1
    add r22,r3
    adc r23,r1
    subi r22,lo8(-SPY_M13_CELL_FLAGS)
    sbci r23,hi8(-SPY_M13_CELL_FLAGS)
    ldi r24,1
    call SpiRamReadU8
#endif
    sbrc r24,2
    rjmp .Lmarked
    mov r20,r24
    ori r20,4
#if SPY_FRAME_HEIGHT == 192
    call spy_frame_flags_write
#else
    ldi r24,1
    call SpiRamWriteU8
#endif
.Lmarked:
    inc r3
    cp r11,r3
    brsh .Lcell
    inc r2
    cp r12,r2
    brsh .Lrow
    .irp n,12,11,10,3,2
    pop r\n
    .endr
    ret


/* Only admission membership changes can damage a remote unchanged sprite.
 * Compare old/new first-eight lists, then dirty boxes of their symmetric
 * difference. Changed records already have both original boxes marked.
 * WORK336..399 holds old Y values until all affected lists are rebuilt. */
.Lrebuild_admission:
#if SPY_FRAME_HEIGHT == 192
    jmp spy_frame_rebuild_admission
#else
    ldi r18,1
    mov r2,r18
.Ladmission_tile_row:
    ldi r24,1
    call spy_frame_row_test
    tst r24
    D_BREQ .Ladmission_next_row
    clr r7
.Ladmission_scanline:
    ldi r26,lo8(WORK+256)
    ldi r27,hi8(WORK+256)
    ldi r18,18
    ldi r19,255
.Lclear_lists:
    st X+,r19
    dec r18
    brne .Lclear_lists
    clr r8
    clr r9
    mov r10,r2
    lsl r10
    lsl r10
    lsl r10
    add r10,r7
    ldi r18,9
    sbrc r4,5
    ldi r18,17
    mov r11,r18
    clr r16
    clr r17
.Ladmission_record:
    ldi r26,lo8(WORK+336)
    ldi r27,hi8(WORK+336)
    add r26,r16
    adc r27,r1
    ld r18,X
    cp r18,r10
    brsh .Lnew_admission
    mov r19,r10
    sub r19,r18
    cp r19,r11
    brsh .Lnew_admission
    mov r18,r8
    cpi r18,8
    brsh .Lnew_admission
    ldi r26,lo8(WORK+257)
    ldi r27,hi8(WORK+257)
    add r26,r8
    adc r27,r1
    st X,r17
    inc r8
.Lnew_admission:
    ldi r26,lo8(WORK)
    ldi r27,hi8(WORK)
    add r26,r17
    adc r27,r1
    ld r18,X
    cp r18,r10
    brsh .Ladmission_record_next
    mov r19,r10
    sub r19,r18
    cp r19,r11
    brsh .Ladmission_record_next
    mov r18,r9
    cpi r18,8
    brsh .Ladmission_record_next
    ldi r26,lo8(WORK+266)
    ldi r27,hi8(WORK+266)
    add r26,r9
    adc r27,r1
    st X,r17
    inc r9
.Ladmission_record_next:
    mov r18,r8
    and r18,r9
    cpi r18,8
    breq .Ladmission_records_done
    subi r17,lo8(-4)
    inc r16
    cpi r16,64
    brsh .Ladmission_records_done
    rjmp .Ladmission_record
.Ladmission_records_done:
    sts WORK+256,r8
    sts WORK+265,r9
    mov r18,r2
    dec r18
    ldi r19,72
    mul r18,r19
    movw r22,r0
    clr r1
    ldi r18,9
    mul r7,r18
    add r22,r0
    adc r23,r1
    clr r1
    subi r22,lo8(-0x19000)
    sbci r23,hi8(-0x19000)
    ldi r24,1
    ldi r20,lo8(WORK+265)
    ldi r21,hi8(WORK+265)
    ldi r18,9
    clr r19
    call SpiRamWriteFrom
    clr r16
.Lmembership_side:
    clr r17
.Lmembership_candidate:
    mov r18,r8
    tst r16
    breq .Lcandidate_count
    mov r18,r9
.Lcandidate_count:
    cp r17,r18
    brsh .Lmembership_side_done
    ldi r26,lo8(WORK+257)
    ldi r27,hi8(WORK+257)
    tst r16
    breq .Lcandidate_pointer
    adiw r26,9
.Lcandidate_pointer:
    add r26,r17
    adc r27,r1
    ld r14,X
    ldi r30,lo8(WORK+266)
    ldi r31,hi8(WORK+266)
    mov r15,r9
    tst r16
    breq .Lother_pointer
    sbiw r30,9
    mov r15,r8
.Lother_pointer:
    mov r18,r15
.Lmember_find:
    tst r18
    breq .Lmember_changed
    ld r19,Z+
    cp r19,r14
    breq .Lmember_next
    dec r18
    rjmp .Lmember_find
.Lmember_changed:
    ldi r26,lo8(WORK)
    ldi r27,hi8(WORK)
    add r26,r14
    adc r27,r1
    ld r24,X+
    adiw r26,2
    ld r22,X
    clr r20
    clr r13
    rcall .Lbox
.Lmember_next:
    inc r17
    rjmp .Lmembership_candidate
.Lmembership_side_done:
    inc r16
    cpi r16,2
    brlo .Lmembership_side
    inc r7
    mov r18,r7
    cpi r18,8
    D_BRLO .Ladmission_scanline
    call spy_frame_row_valid
.Ladmission_next_row:
    inc r2
    mov r18,r2
    cpi r18,29
    D_BRLO .Ladmission_tile_row
    .irp n,0,1,2,3
    sts spy_frame_admission_rows+\n,r1
    .endr
    ret
#endif

/* r2=source tile row1..28; r24=mask selector0 damage,1 admission,2 valid. */
.Lrow_pointer:
    mov r18,r2
    dec r18
    mov r19,r18
    lsr r18
    lsr r18
    lsr r18
    lsl r24
    lsl r24
    add r18,r24
    ldi r26,lo8(spy_frame_damage_rows)
    ldi r27,hi8(spy_frame_damage_rows)
    add r26,r18
    adc r27,r1
    andi r19,7
    ldi r18,1
.Lrow_bit:
    tst r19
    breq .Lrow_pointed
    lsl r18
    dec r19
    rjmp .Lrow_bit
.Lrow_pointed:
    ret
spy_frame_row_test:
    rcall .Lrow_pointer
    ld r24,X
    and r24,r18
    ret
spy_frame_row_valid:
    ldi r24,2
    rcall .Lrow_pointer
    ld r19,X
    or r19,r18
    st X,r19
    ret
.Lmark_row:
    clr r24
    rcall .Lrow_pointer
    ld r19,X
    or r19,r18
    st X,r19
    tst r13
    breq .Lmark_row_done
    adiw r26,4
    ld r19,X
    or r19,r18
    st X,r19
.Lmark_row_done:
    ret
