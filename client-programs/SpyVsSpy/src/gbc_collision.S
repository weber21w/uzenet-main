/* Original GBC collision: 01:455C/4611/463B/4680/469E, 00:3924.
 * Initial room maps and tile properties are extracted from the immutable ROM
 * and its checked source WRAM epoch. No replacement bounding boxes are used.
 * Dynamic floor objects, shared-room contact and room loading remain pending. */
#include <avr/io.h>
#include "../data/gbc/collision/data.inc"
.section .bss
.global gbc_pending_exit
gbc_pending_exit: .skip 2
.section .text.gbc_collision_query,"ax",@progbits
.global gbc_collision_query
/* r24=source X, r22=source Y, r20=view 0/1 -> r18=shape | source X-flip.
 * Normal room probes have X<128 and Y<72. Preserve coordinates and actor Y. */
gbc_collision_query:
    mov r18,r22
    andi r18,248
    ldi r19,4
    mul r18,r19
    movw r30,r0
    clr r1
    mov r18,r24
    .rept 3
    lsr r18
    .endr
    or r30,r18
    tst r20
    breq .Lquery_base
    subi r30,lo8(-288)
    sbci r31,hi8(-288)
.Lquery_base:
    ldi r18,lo8(gbc_collision_cells)
    ldi r19,hi8(gbc_collision_cells)
    add r30,r18
    adc r31,r19
    lpm r18,Z
    ret
.section .text.gbc_collision_shape,"ax",@progbits
.global gbc_collision_shape
/* 01:461D..469D. r24=X, r22=Y, r18=source shape/mirror -> r24=blocked.
 * The original X sign-bit guard precedes lookup; source subpixel arithmetic
 * determines edges rather than treating an entire tile as solid. */
gbc_collision_shape:
    sbrc r24,7
    rjmp .Lshape_block
    andi r24,7
    andi r22,7
    mov r19,r18
    andi r19,15
    breq .Lshape_free
    cpi r19,2
    breq .Lshape_slope
    cpi r19,3
    breq .Lshape_edge
    cpi r19,4
    brne .Lshape_block
    sbrc r18,5
    rjmp .Lshape_corner_mirrored
    cpi r24,5
    brlo .Lshape_block
    rjmp .Lshape_slope
.Lshape_corner_mirrored:
    cpi r24,3
    brsh .Lshape_block
.Lshape_slope:
    sbrc r18,5
    rjmp .Lshape_mirrored
    add r24,r22
    cpi r24,7
    brlo .Lshape_block
    rjmp .Lshape_free
.Lshape_mirrored:
    cp r22,r24
    brlo .Lshape_block
    rjmp .Lshape_free
.Lshape_edge:
    cpi r22,2
    brsh .Lshape_block
.Lshape_free:
    clr r24
    ret
.Lshape_block:
    ldi r24,1
    ret
.section .text.gbc_door_exit,"ax",@progbits
.global gbc_door_exit
/* 01:4DA3..4EBE exit predicate/entrance contract, stopping before room loading.
 * Y=actor, r22=original door flags. Return r24=direction+1 or zero;
 * r22/r23=entrance X/Y and r18/r19=signed room-grid dx/dy on an exit.
 * Keep the actor unchanged until the future room loader can commit the change. */
gbc_door_exit:
    andi r22,3
    cpi r22,3
    brne .Ldoor_none
    ldd r18,Y+5
    ldd r24,Y+0x12
    ldd r23,Y+0x16
    tst r18
    breq .Ldoor_down
    cpi r18,1
    breq .Ldoor_up
    cpi r23,46
    brlo .Ldoor_none
    cpi r23,56
    brsh .Ldoor_none
    cpi r18,2
    breq .Ldoor_left
    cpi r18,3
    brne .Ldoor_none
    cpi r24,112
    brlo .Ldoor_none
    ldi r24,4
    ldi r22,16
    ldi r23,50
    ldi r18,1
    clr r19
    ret
.Ldoor_left:
    cpi r24,16
    brsh .Ldoor_none
    ldi r24,3
    ldi r22,112
    ldi r23,50
    ldi r18,255
    clr r19
    ret
.Ldoor_down:
    cpi r23,68
    brlo .Ldoor_none
    ldi r24,1
    ldi r22,64
    ldi r23,32
    clr r18
    ldi r19,1
    ret
.Ldoor_up:
    cpi r23,28
    brsh .Ldoor_none
    ldi r24,2
    ldi r22,64
    ldi r23,65
    clr r18
    ldi r19,255
    ret
.Ldoor_none:
    clr r24
    clr r22
    clr r23
    clr r18
    clr r19
    ret
.section .text.gbc_collision_update,"ax",@progbits
.global gbc_collision_update
/* 01:455C: clear last contact, test exits, then the three foot probes at
 * X-4, X, X+3. Only the two initial closed-door room contexts are integrated.
 * Source state 9 rolls back without changing its animation; walking state 1
 * rolls back, selects the original idle record, and sets source facing bit 5. */
gbc_collision_update:
    ldd r18,Y+0x0c
    andi r18,247
    std Y+0x0c,r18
    ld r18,Y
    clr r20
    sbrc r18,6
    ldi r20,1
    ldi r30,lo8(gbc_pending_exit)
    ldi r31,hi8(gbc_pending_exit)
    add r30,r20
    adc r31,r1
    st Z,r1
    sbrs r18,7
    ret
    sbrc r18,4
    ret
    ldd r18,Y+2
    cpi r18,1
    breq .Lcollision_active
    cpi r18,9
    breq .Lcollision_active
    ret
.Lcollision_active:
    mov r19,r20
    lsl r19
    lsl r19
    ldd r18,Y+5
    add r19,r18
    ldi r30,lo8(gbc_collision_doors)
    ldi r31,hi8(gbc_collision_doors)
    add r30,r19
    adc r31,r1
    lpm r22,Z
    call gbc_door_exit
    tst r24
    breq .Lcollision_feet
    /* Explicit pending transition; do not invent a scene or silently clamp an
     * open doorway while the source room loader is still untranslated. */
    ldi r30,lo8(gbc_pending_exit)
    ldi r31,hi8(gbc_pending_exit)
    add r30,r20
    adc r31,r1
    st Z,r24
    ldi r18,16
    sts gbc_logic_fault,r18
    ret
.Lcollision_feet:
    ldi r21,252
    rcall .Lcollision_probe
    clr r21
    rcall .Lcollision_probe
    ldi r21,3
    rcall .Lcollision_probe
    ret
.Lcollision_probe:
    ldd r18,Y+2
    cpi r18,1
    breq .Lprobe_active
    cpi r18,9
    breq .Lprobe_active
    ret
.Lprobe_active:
    ldd r24,Y+0x12
    add r24,r21
    ldd r22,Y+0x16
    sbrc r24,7
    rjmp .Lcollision_block
    ld r18,Y
    clr r20
    sbrc r18,6
    ldi r20,1
    call gbc_collision_query
    call gbc_collision_shape
    tst r24
    brne .Lcollision_block
    ret
.Lcollision_block:
    ldd r18,Y+0x0c
    ori r18,8
    std Y+0x0c,r18
    ldd r18,Y+2
    cpi r18,9
    breq .Lcollision_rollback
    ldd r24,Y+5
    call gbc_set_animation
    std Y+2,r1
    ld r18,Y
    ori r18,32
    st Y,r18
.Lcollision_rollback:
    ldd r18,Y+0x14
    ldd r19,Y+0x15
    std Y+0x12,r18
    std Y+0x13,r19
    ldd r18,Y+0x18
    ldd r19,Y+0x19
    std Y+0x16,r18
    std Y+0x17,r19
    ldd r18,Y+2
    cpi r18,9
    breq .Lcollision_done
    call gbc_animation_update
.Lcollision_done:
    ret
