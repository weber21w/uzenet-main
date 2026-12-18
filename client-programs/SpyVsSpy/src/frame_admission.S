/* Native interval-based sprite admission. No source CPU/PPU clock model.
 * Ascending OAM records append to their intersecting scanlines, capped at8.
 * Cached prior lists replace rescanning all64 old records on every line.
 * WORK256..327=old8x9 lists, WORK336..407=new8x9 lists.
 * Original sprite Y+1 positioning,8/16 height and first-eight order remain.
 */
#include "mode13_config.h"
#if SPY_FRAME_HEIGHT == 192
#define WORK SPY_M13_ZP
.macro A_BREQ target
    brne .Laskip\@
    rjmp \target
.Laskip\@:
.endm
.section .text.spy_frame_build_admission,"ax",@progbits
.global spy_frame_build_admission,spy_frame_rebuild_admission
/* r2=source tile row; r4=control. Preserve r2..r6,r12..r15,Y.
 * Scratch r7..r11,r16..r27,Z. New72 bytes are at WORK336. */
spy_frame_build_admission:
    ldi r26,lo8(WORK+336)
    ldi r27,hi8(WORK+336)
    rcall .Lempty_lists
    mov r10,r2
    lsl r10
    lsl r10
    lsl r10
    mov r11,r10
    ldi r18,7
    add r11,r18
    clr r16
.Lsprite:
    ldi r26,lo8(WORK)
    ldi r27,hi8(WORK)
    add r26,r16
    adc r27,r1
    ld r18,X
    cp r18,r11
    brsh .Lnext_sprite
    mov r19,r18
    ldi r24,8
    sbrc r4,5
    ldi r24,16
    add r19,r24
    cp r19,r10
    brlo .Lnext_sprite
    mov r8,r18
    inc r8
    cp r8,r10
    brsh .Lfirst_in_row
    mov r8,r10
.Lfirst_in_row:
    sub r8,r10
    mov r9,r19
    sub r9,r10
    ldi r18,7
    cp r9,r18
    brlo .Llast_in_row
    mov r9,r18
.Llast_in_row:
    ldi r18,9
    mul r8,r18
    ldi r26,lo8(WORK+336)
    ldi r27,hi8(WORK+336)
    add r26,r0
    adc r27,r1
    clr r1
    ld r18,X
    cpi r18,8
    brsh .Lnext_line
    movw r30,r26
    add r30,r18
    adc r31,r1
    adiw r30,1
    st Z,r16
    inc r18
    st X,r18
.Lnext_line:
    inc r8
    cp r9,r8
    brsh .Llast_in_row
.Lnext_sprite:
    subi r16,lo8(-4)
    brne .Lsprite
    ret

.Lempty_lists:
    ldi r17,8
    ldi r18,255
.Lempty_line:
    st X+,r1
    .rept 8
    st X+,r18
    .endr
    dec r17
    brne .Lempty_line
    ret

.section .text.spy_frame_rebuild_admission,"ax",@progbits
spy_frame_rebuild_admission:
    ldi r18,2
    mov r2,r18
.Lrow:
    mov r18,r2
    cpi r18,14
    breq .Lnext_row_jump
    ldi r24,1
    call spy_frame_row_test
    tst r24
    brne .Lchanged
.Lnext_row_jump:
    rjmp .Lnext_row
.Lchanged:
    ldi r24,2
    call spy_frame_row_test
    tst r24
    breq .Lold_empty
    rcall .Lcache_address
    ldi r24,1
    ldi r20,lo8(WORK+256)
    ldi r21,hi8(WORK+256)
    ldi r18,72
    clr r19
    call SpiRamReadInto
    rjmp .Lold_ready
.Lold_empty:
    /* Any previously drawn sprite row has a valid admission cache. If the
     * prior row was empty, no old sprite was admitted there. Mask/control
     * changes take the full rebuild path rather than this incremental path. */
    ldi r26,lo8(WORK+256)
    ldi r27,hi8(WORK+256)
    rcall .Lempty_lists
.Lold_ready:
    call spy_frame_build_admission
    clr r7
.Lline:
    ldi r18,9
    mul r7,r18
    ldi r26,lo8(WORK+256)
    ldi r27,hi8(WORK+256)
    add r26,r0
    adc r27,r1
    clr r1
    ld r8,X
    adiw r26,63
    adiw r26,17
    ld r9,X
    clr r16
    clr r17
.Lmerge:
    cp r16,r8
    brlo .Lcandidates
    cp r17,r9
    A_BREQ .Lline_done
.Lcandidates:
    ldi r18,255
    mov r10,r18
    mov r11,r18
    ldi r18,9
    mul r7,r18
    ldi r26,lo8(WORK+257)
    ldi r27,hi8(WORK+257)
    add r26,r0
    adc r27,r1
    clr r1
    cp r16,r8
    brsh .Lnew_candidate
    movw r30,r26
    add r30,r16
    adc r31,r1
    ld r10,Z
.Lnew_candidate:
    cp r17,r9
    brsh .Lcompare
    adiw r26,63
    adiw r26,17
    add r26,r17
    adc r27,r1
    ld r11,X
.Lcompare:
    cp r10,r11
    breq .Lsame_member
    brsh .Lnew_only
    mov r14,r10
    inc r16
    rjmp .Ldamage_member
.Lnew_only:
    mov r14,r11
    inc r17
.Ldamage_member:
    /* Changed records already have both boxes marked. An unchanged record
     * exposed/removed on multiple scanlines needs its box marked only once. */
    mov r24,r14
    call spy_frame_sprite_damage_once
    tst r24
    brne .Lfirst_damage
    rjmp .Lmerge
.Lfirst_damage:
    ldi r26,lo8(WORK)
    ldi r27,hi8(WORK)
    add r26,r14
    adc r27,r1
    ld r24,X+
    adiw r26,2
    ld r22,X
    clr r20
    clr r13
    call spy_frame_damage_box
    rjmp .Lmerge
.Lsame_member:
    inc r16
    inc r17
    rjmp .Lmerge
.Lline_done:
    inc r7
    ldi r18,8
    cp r7,r18
    brsh .Lsave
    rjmp .Lline
.Lsave:
    rcall .Lcache_address
    ldi r24,1
    ldi r20,lo8(WORK+336)
    ldi r21,hi8(WORK+336)
    ldi r18,72
    clr r19
    call SpiRamWriteFrom
    call spy_frame_row_valid
.Lnext_row:
    inc r2
    ldi r18,27
    cp r2,r18
    brsh .Ldone
    rjmp .Lrow
.Ldone:
    .irp n,0,1,2,3
    sts spy_frame_admission_rows+\n,r1
    .endr
    ret
.Lcache_address:
    mov r18,r2
    dec r18
    ldi r19,72
    mul r18,r19
    movw r22,r0
    clr r1
    subi r22,lo8(-0x19000)
    sbci r23,hi8(-0x19000)
    ret

.section .progmem.spy_frame_damage_bits,"a",@progbits
.Ldamage_bits: .byte 1,2,4,8,16,32,64,128
.section .text.spy_frame_sprite_damage_once,"ax",@progbits
.global spy_frame_sprite_damage_once
/* r24=OAM byte offset; returns1 on first visit,0 if boxes already covered.
 * The8-byte bitset at WORK328 survives old/new admission list construction. */
spy_frame_sprite_damage_once:
    mov r18,r24
    lsr r18
    lsr r18
    andi r18,7
    ldi r30,lo8(.Ldamage_bits)
    ldi r31,hi8(.Ldamage_bits)
    add r30,r18
    adc r31,r1
    lpm r19,Z
    .rept 5
    lsr r24
    .endr
    ldi r26,lo8(WORK+328)
    ldi r27,hi8(WORK+328)
    add r26,r24
    adc r27,r1
    ld r18,X
    mov r24,r18
    and r24,r19
    brne .Lalready_damaged
    or r18,r19
    st X,r18
    ldi r24,1
    ret
.Lalready_damaged:
    clr r24
    ret
#endif
