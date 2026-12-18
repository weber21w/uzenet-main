/* GPL-3.0-or-later. Adapted from SFA2/fifo_display/compositor.s.
 * Same register-resident clipping/address pipeline; MK uses screen-coordinate
 * bounds and its existing background/effect adapters. Never mask interrupts.
 */
#include <avr/io.h>
#if MK_ASM_SPAN
/* Simulation helpers use call-clobbered registers and never mask interrupts. */
.macro MOVE_PTR lo,hi,symbol
    movw \lo,r20
    subi \lo,lo8(-(\symbol))
    sbci \hi,hi8(-(\symbol))
.endm
/* Held Back follows current root ordering; ties use Left for either pad.
 * ABI: actor r24, keys r23:r22, byte result r24. Only joypad bits 6/7 matter. */
/* These unchanged helpers fill otherwise unused flash before the aligned
 * mixer LUTs. AVR executes this section in flash like the other .text inputs. */
.section .progmem.gcc.mk_helpers,"ax",@progbits
.global BackHeld
.type BackHeld,@function
BackHeld:
    lds r18,mk_x
    lds r19,mk_x+1
    tst r24
    breq .Lback_player_one
    cp r18,r19
    rjmp .Lback_direction
.Lback_player_one:
    cp r19,r18
.Lback_direction:
    bst r22,6
    brcc .Lback_return
    bst r22,7
.Lback_return:
    clr r24
    bld r24,0
    ret
.size BackHeld,.-BackHeld

.section .progmem.gcc.mk_helpers,"ax",@progbits
.global MovementAction
.type MovementAction,@function
MovementAction:
    clr r25
    movw r30,r24
    subi r30,lo8(-(mk_stance))
    sbci r31,hi8(-(mk_stance))
    ld r19,Z
    cpi r19,4
    brne .Lmovement_action_default
    movw r30,r24
    subi r30,lo8(-(jump_dx))
    sbci r31,hi8(-(jump_dx))
    ld r18,Z
    tst r18
    breq .Lmovement_action_default
    tst r24
    breq .Lmovement_direction
    lds r18,mk_endurance_entering
    tst r18
    brne .Lmovement_action_default
.Lmovement_direction:
    movw r30,r24
    subi r30,lo8(-(jump_action))
    sbci r31,hi8(-(jump_action))
    ld r24,Z
    ret
.Lmovement_action_default:
    mov r24,r19
    dec r24
    ret
.size MovementAction,.-MovementAction

/* Q4 world movement, including signed offscreen endurance entrances.
 * r24 actor, r22 signed amount; r1 is zero on every exit. */
.section .text.MoveFraction,"ax",@progbits
.global MoveFraction
.type MoveFraction,@function
MoveFraction:
    mov r20,r24
    clr r21
    MOVE_PTR r26,r27,mk_x
    MOVE_PTR r30,r31,position_fraction
    clr r23
    sbrc r22,7
    dec r23
    tst r20
    breq .Lmove_local
    lds r18,mk_endurance_entering
    tst r18
    breq .Lmove_local
    lds r18,mk_entrance_x
    lds r19,mk_entrance_x+1
    add r18,r22
    adc r19,r23
    sts mk_entrance_x,r18
    sts mk_entrance_x+1,r19
    rjmp .Lmove_clip
.Lmove_local:
    ld r18,X
    ldi r19,16
    mul r18,r19
    movw r18,r0
    clr r1
    ld r24,Z
    add r18,r24
    adc r19,r1
    add r18,r22
    adc r19,r23
.Lmove_clip:
    sbrc r19,7
    rjmp .Lmove_zero
    cpi r19,7
    brlo .Lmove_store
    ldi r18,0
    ldi r19,7
    rjmp .Lmove_store
.Lmove_zero:
    clr r18
    clr r19
.Lmove_store:
    mov r24,r18
    swap r24
    andi r24,15
    swap r19
    or r24,r19
    st X,r24
    andi r18,15
    st Z,r18
    ret
.size MoveFraction,.-MoveFraction

/* Native walk hold mask and signed 12/15 Q4 step. Tail exit avoids another
 * saved register frame while preserving the measured animation phase. */
.section .text.WalkMove,"ax",@progbits
.global WalkMove
.type WalkMove,@function
WalkMove:
    mov r20,r24
    clr r21
    mov r25,r22
    lds r18,mk_x
    lds r19,mk_x+1
    tst r20
    breq .Lwalk_positions
    mov r24,r18
    mov r18,r19
    mov r19,r24
.Lwalk_positions:
    clr r24
    cp r18,r19
    brlo .Lwalk_facing
    brne .Lwalk_face_left
    mov r24,r20
    rjmp .Lwalk_facing
.Lwalk_face_left:
    inc r24
.Lwalk_facing:
    clr r19
    sbrc r25,7
    inc r19
    eor r19,r24
    ldi r24,2
    breq .Lwalk_action
    dec r24
.Lwalk_action:
    MOVE_PTR r30,r31,mk_fighter
    ld r18,Z
.Lwalk_modulo:
    cpi r18,7
    brlo .Lwalk_phase
    subi r18,7
    rjmp .Lwalk_modulo
.Lwalk_phase:
    clr r19
    MOVE_PTR r30,r31,oldfighter
    ld r22,Z
    cp r22,r18
    brne .Lwalk_mask
    MOVE_PTR r30,r31,oldmotion
    ld r22,Z
    cp r22,r24
    brne .Lwalk_mask
    MOVE_PTR r30,r31,sample
    ld r19,Z
.Lwalk_mask:
    swap r18
    cpi r24,2
    brne .Lwalk_mask_phase
    ori r18,8
.Lwalk_mask_phase:
    mov r22,r19
    lsr r22
    lsr r22
    lsr r22
    add r18,r22
    ldi r30,lo8(mk_walk_active)
    ldi r31,hi8(mk_walk_active)
    add r30,r18
    adc r31,r1
    lpm r22,Z
    andi r19,7
    breq .Lwalk_speed
.Lwalk_shift:
    lsr r22
    dec r19
    brne .Lwalk_shift
.Lwalk_speed:
    sbrs r22,0
    rjmp .Lwalk_no_step
    ldi r22,12
    cpi r24,2
    brne .Lwalk_signed
    ldi r22,15
.Lwalk_signed:
    sbrc r25,7
    neg r22
    rjmp .Lwalk_exit
.Lwalk_no_step:
    clr r22
.Lwalk_exit:
    mov r24,r20
    jmp MoveFraction
.size WalkMove,.-WalkMove

/* Cached movement advancement. r20:r21 is the actor index, r22:r23 the
 * sample pointer. MovementAction preserves these registers, X and r0. */
.section .text.MovementPose,"ax",@progbits
.global MovementPose
.type MovementPose,@function
MovementPose:
    mov r20,r24
    clr r21
    movw r30,r20
    lsl r30
    lsl r30
    subi r30,lo8(-(movement_current))
    sbci r31,hi8(-(movement_current))
    movw r22,r30
    ldd r18,Z+2
    ldd r19,Z+3
    MOVE_PTR r26,r27,mk_contact_hold
    ld r24,X
    tst r24
    breq .Lmovement_unheld
    dec r24
    st X,r24
    rjmp .Lmovement_return
.Lmovement_unheld:
    MOVE_PTR r30,r31,mk_movement_done
    ld r25,Z
    tst r25
    brne .Lmovement_return
    MOVE_PTR r26,r27,mk_movement_tick
    ld r24,X
    sbrc r24,7
    rjmp .Lmovement_fall
    inc r24
    st X,r24
    cp r24,r18
    brlo .Lmovement_return
    st X,r1
    MOVE_PTR r26,r27,mk_movement_step
    ld r25,X
    inc r25
    breq .Lmovement_done
    mov r0,r25
    mov r24,r20
    call MovementAction
    mov r25,r0
    MOVE_PTR r30,r31,mk_fighter
    ld r18,Z
.Lmovement_modulo:
    cpi r18,7
    brlo .Lmovement_length
    subi r18,7
    rjmp .Lmovement_modulo
.Lmovement_length:
    ldi r19,6
    mul r18,r19
    ldi r30,lo8(mk_movement_lengths)
    ldi r31,hi8(mk_movement_lengths)
    add r30,r0
    adc r31,r1
    clr r1
    add r30,r24
    adc r31,r1
    lpm r18,Z
    cp r25,r18
    brsh .Lmovement_done
    st X,r25
    rjmp .Lmovement_return
.Lmovement_done:
    MOVE_PTR r26,r27,mk_movement_done
    ldi r24,1
    st X,r24
.Lmovement_return:
    movw r30,r22
    ld r24,Z+
    ld r25,Z
    ret
.Lmovement_fall:
    tst r19
    breq .Lmovement_done
    inc r24
    st X,r24
    subi r24,129
    ldi r30,lo8(.Lmovement_drop)
    ldi r31,hi8(.Lmovement_drop)
    add r30,r24
    adc r31,r1
    lpm r18,Z
    andi r19,127
    sub r19,r18
    brcc .Lmovement_fall_store
    clr r19
.Lmovement_fall_store:
    movw r30,r22
    std Z+3,r19
    tst r19
    brne .Lmovement_return
    MOVE_PTR r26,r27,mk_contact_hold
    ldi r24,2
    st X,r24
    rjmp .Lmovement_return
.Lmovement_drop:
    .byte 0,1,1,1,2,2,2,3,2,4,3,4,4,5,5,5,5
    .balign 2
.size MovementPose,.-MovementPose

/* Bounds histories are 232 or 464 bytes: 29 or 58 eight-byte blocks.
 * ABI: destination r25:r24, source r23:r22, nonzero blocks r20. */
.section .text.CopyBounds,"ax",@progbits
.global CopyBounds
.type CopyBounds,@function
CopyBounds:
    movw r26,r24
    movw r30,r22
.Lcopy_bounds:
    .rept 8
    ld r0,Z+
    st X+,r0
    .endr
    dec r20
    brne .Lcopy_bounds
    ret
.size CopyBounds,.-CopyBounds
/* Zero pairs of bound bytes. Unlike SPI transfers, zero rows are valid. */
.section .text.ClearBounds,"ax",@progbits
.global ClearBounds
.type ClearBounds,@function
ClearBounds:
    movw r26,r24
    tst r22
    breq .Lclear_done
.Lclear_row:
    st X+,r1
    st X+,r1
    dec r22
    brne .Lclear_row
.Lclear_done:
    ret
.size ClearBounds,.-ClearBounds
/* Translate packed local bounds in place. ABI: r25:r24 pointer, r23:r22
 * signed screen X, r20 nonzero row count. Empty rows stay empty. Only
 * call-clobbered registers are used; interrupts remain enabled. */
.section .text.ClipBounds,"ax",@progbits
.global ClipBounds
.type ClipBounds,@function
.macro CLIP_EDGE
    clr r21
    add r18,r22
    adc r21,r23
    sbrc r21,7
    rjmp .Lclip_zero\@
    tst r21
    brne .Lclip_max\@
    cpi r18,161
    brlo .Lclip_done\@
.Lclip_max\@:
    ldi r18,160
    rjmp .Lclip_done\@
.Lclip_zero\@:
    clr r18
.Lclip_done\@:
.endm
ClipBounds:
    movw r30,r24
.Lclip_row:
    ld r18,Z
    ldd r19,Z+1
    cp r18,r19
    breq .Lclip_next
    CLIP_EDGE
    st Z,r18
    mov r18,r19
    CLIP_EDGE
    std Z+1,r18
.Lclip_next:
    adiw r30,2
    dec r20
    brne .Lclip_row
    ret
.size ClipBounds,.-ClipBounds
.section .text.Span,"ax",@progbits
.global Span
.type Span,@function
Span:
    push r10
    push r11
    push r12
    push r13
    push r14
    push r28
    push r29
    mov r10,r24
    mov r11,r22
    call SpanBackground
    lds r12,line
    mov r18,r12
    subi r18,10
    cpi r18,116
    brlo 1f
    rjmp .Lmk_effects
1:  lsl r18
    mov r13,r18
    clr r14
    /* The streaming blitters preserve Y. Advance the descriptor pointer
     * once per actor instead of rebuilding its address for every visit. */
    ldi r28,lo8(draw_stamp+40)
    ldi r29,hi8(draw_stamp+40)
.Lmk_actor:
    ldi r30,lo8(bounds+928)
    ldi r31,hi8(bounds+928)
    tst r14
    breq .Lmk_bounds_ready
    subi r30,lo8(-232)
    sbci r31,hi8(-232)
.Lmk_bounds_ready:
    add r30,r13
    adc r31,r1
    ld r20,Z+
    ld r21,Z
    cp r20,r10
    brsh 2f
    mov r20,r10
2:  cp r21,r11
    brlo 3f
    mov r21,r11
3:  cp r20,r21
    brlo 4f
    rjmp .Lmk_next
4:  mov r25,r21
    sub r25,r20
    lsr r25
    ldd r18,Y+6
    mov r19,r12
    sub r19,r18
    ldd r18,Y+7
    lsr r18
    mul r19,r18
    ld r22,Y
    ldd r23,Y+1
    ldd r24,Y+2
    add r22,r0
    adc r23,r1
    clr r1
    adc r24,r1
    ldd r19,Y+4
    mov r18,r20
    sub r18,r19
    lsr r18
    add r22,r18
    adc r23,r1
    adc r24,r1
    mov r18,r20
    sub r18,r10
    lsr r18
    ldi r20,lo8(row)
    ldi r21,hi8(row)
    add r20,r18
    adc r21,r1
    mov r18,r25
    ldi r30,lo8(mk_action)
    ldi r31,hi8(mk_action)
    add r30,r14
    adc r31,r1
    ld r19,Z
    cpi r19,14
    breq .Lmk_frozen
    call WalkSpiBlit
    rjmp .Lmk_next
.Lmk_frozen:
    call WalkSpiFrozen
.Lmk_next:
    adiw r28,10
    inc r14
    mov r18,r14
    cpi r18,2
    breq .Lmk_effects
    rjmp .Lmk_actor
.Lmk_effects:
    mov r24,r10
    mov r22,r11
    /* All live results are in call-clobbered argument registers. Restore
     * our frame before tail-calling C, as in SFA2's GraphicsWrite exit. */
    pop r29
    pop r28
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    jmp SpanEffects
.size Span,.-Span

/* SFA2's two-history damage construction, adapted to MK's clipped bounds.
 * Keep both intervals in registers; C handles only the uncommon overlays.
 */
.section .text.RowDamage,"ax",@progbits
.global RowDamage
.type RowDamage,@function
RowDamage:
    push r17
    /* No C calls occur before the tail exit. Keep the two intervals and
     * their indexing state in call-clobbered registers; only delta is saved. */
    lds r21,back
    subi r21,61
    lds r17,scroll_delta
    lds r22,line
    subi r22,10
    clr r23
.Ldamage_actor:
    ldi r26,160
    clr r27
    mov r18,r22
    cpi r18,116
    brsh .Ldamage_done
    ldi r30,lo8(dirty_actor)
    ldi r31,hi8(dirty_actor)
    add r30,r23
    adc r31,r1
    ld r18,Z
    tst r18
    breq .Ldamage_done
    ldi r30,lo8(bounds+928)
    ldi r31,hi8(bounds+928)
    rcall .Ldamage_index
    ld r18,Z+
    ld r19,Z
    cp r18,r19
    breq 1f
    mov r26,r18
    mov r27,r19
1:  ldi r30,lo8(valid)
    ldi r31,hi8(valid)
    add r30,r21
    adc r31,r1
    ld r18,Z
    tst r18
    breq .Ldamage_done
    ldi r30,lo8(bounds)
    ldi r31,hi8(bounds)
    tst r21
    breq 2f
    subi r30,lo8(-464)
    sbci r31,hi8(-464)
2:  rcall .Ldamage_index
    ld r18,Z+
    ld r20,Z
    cp r18,r20
    breq .Ldamage_done
    clr r19
    sbrc r17,7
    dec r19
    clr r0
    add r20,r17
    adc r0,r19
    clr r1
    add r18,r17
    adc r1,r19
    /* Clipping must inspect the high byte too: 160 + 96 is 256, not 0. */
    tst r1
    breq .Ldamage_left_byte
    sbrc r1,7
    rjmp .Ldamage_left_zero
    ldi r18,160
    rjmp .Ldamage_left_byte
.Ldamage_left_zero:
    clr r18
.Ldamage_left_byte:
    cp r18,r26
    brsh 3f
    mov r26,r18
3:  sbrc r0,7
    rjmp .Ldamage_done
    tst r0
    brne .Ldamage_right_max
    cpi r20,161
    brlo 4f
.Ldamage_right_max:
    ldi r20,160
4:  cp r27,r20
    brsh .Ldamage_done
    mov r27,r20
.Ldamage_done:
    clr r1
    tst r23
    brne .Ldamage_emit
    mov r24,r26
    mov r25,r27
    inc r23
    rjmp .Ldamage_actor
.Ldamage_emit:
    mov r22,r25
    mov r20,r26
    mov r18,r27
    pop r17
    jmp RowOverlay
.Ldamage_index:
    tst r23
    breq .Ldamage_index_line
    subi r30,lo8(-232)
    sbci r31,hi8(-232)
.Ldamage_index_line:
    mov r18,r22
    lsl r18
    add r30,r18
    adc r31,r1
    ret
.size RowDamage,.-RowDamage
#endif
#if MK_ASM_SPAN
.section .text.ActorRange,"ax",@progbits
.global ActorRange
ActorRange:
    ldi r26,lo8(bounds+928)
    ldi r27,hi8(bounds+928)
    ldi r30,lo8(bounds+1160)
    ldi r31,hi8(bounds+1160)
    ldi r24,128
    clr r25
    ldi r18,10
.Lrange_loop:
    ld r19,X+
    ld r20,X+
    sub r19,r20
    ld r20,Z+
    ld r21,Z+
    sub r20,r21
    or r19,r20
    brne .Lrange_top_found
    inc r18
    cpi r18,126
    brne .Lrange_loop
    sts current_top,r24
    sts current_bottom,r25
    ret
.Lrange_top_found:
    sts current_top,r18
    /* Both buffers are stable until presentation. Search inward from the
     * opposite end; the first pass guarantees at least one occupied row. */
    ldi r26,lo8(bounds+1160)
    ldi r27,hi8(bounds+1160)
    ldi r30,lo8(bounds+1392)
    ldi r31,hi8(bounds+1392)
    ldi r18,126
.Lrange_reverse:
    ld r19,-X
    ld r20,-X
    sub r19,r20
    ld r20,-Z
    ld r21,-Z
    sub r20,r21
    or r19,r20
    brne .Lrange_bottom_found
    dec r18
    rjmp .Lrange_reverse
.Lrange_bottom_found:
    sts current_bottom,r18
    ret
#endif
