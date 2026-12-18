/* Original sprite selection/position producers, native AVR assembly.
 * $8A19/$8AC7 select original PRG records, $8B98 draws held objects,
 * $9B82/$9B9B submit the players and $9BB4 projects split-screen positions.
 * r25:r24 = loaded source zero-page base; return r24=0 or the graphics/data
 * error. r2-r17/Y preserved, r1=0. Draw commands $00..$D7 are defined by the
 * original data; an out-of-catalog command returns 2 before submission.
 * Uses full source graphics services, including their pad-sample callbacks.
 * Source work timing and interruption remain the scheduler's responsibility.
 */
.macro GET reg,offset
    movw r26,r14
    subi r26,lo8(-(\offset))
    sbci r27,hi8(-(\offset))
    ld \reg,X
.endm
.macro SET offset,reg
    movw r26,r14
    subi r26,lo8(-(\offset))
    sbci r27,hi8(-(\offset))
    st X,\reg
.endm
.macro ENTER
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    movw r14,r24
.endm
.macro LEAVE
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    ret
.endm

.section .text.spy_source_draw_8a19,"ax",@progbits
.global spy_source_draw_8a19
spy_source_draw_8a19:
    ENTER
    call .Ldraw
    LEAVE

/* Preserve the producer's loop/index registers around the command decoder.
 * The source branches are retained, including the secondary $8A91 mapping.
 * Read operands as data from cached PRG; this is not instruction dispatch. */
.Ldraw:
    push r16
    push r17
    GET r24,0x69
    cpi r24,0xd8
    brlo .Ldraw_valid
    ldi r24,2
    rjmp .Ldraw_return
.Ldraw_valid:
    cpi r24,0x3b
    brlo .Ldraw_single
    cpi r24,0x40
    brlo .Ldraw_pair_3b
    cpi r24,0x51
    brlo .Ldraw_single
    cpi r24,0x57
    brlo .Ldraw_pair_4c
    cpi r24,0x62
    brlo .Ldraw_single
    cpi r24,0x92
    brlo .Ldraw_pair_57
    cpi r24,0xaa
    brlo .Ldraw_single_30
    cpi r24,0xd6
    brsh .Ldraw_pair_7d
    cpi r24,0xca
    brsh .Ldraw_lookup
    cpi r24,0xbc
    brsh .Ldraw_pair_71
    cpi r24,0xba
    brsh .Ldraw_single_40
    subi r24,0x6f
    rjmp .Ldraw_pair
.Ldraw_pair_3b:
    subi r24,0x3b
    rjmp .Ldraw_pair
.Ldraw_pair_4c:
    subi r24,0x4c
    rjmp .Ldraw_pair
.Ldraw_pair_57:
    subi r24,0x57
    rjmp .Ldraw_pair
.Ldraw_pair_7d:
    subi r24,0x7d
    rjmp .Ldraw_pair
.Ldraw_pair_71:
    subi r24,0x71
.Ldraw_pair:
    lsl r24
    mov r16,r24
    ldi r17,2
.Ldraw_pair_read:
    ldi r22,lo8(0x8ae2)
    ldi r23,hi8(0x8ae2)
    add r22,r16
    adc r23,r1
    call spy_data_read
    tst r25
    brne .Ldraw_bad
    call .Lrecord
    tst r24
    brne .Ldraw_return
    inc r16
    dec r17
    brne .Ldraw_pair_read
    rjmp .Ldraw_return
.Ldraw_lookup:
    subi r24,0xca
    ldi r22,lo8(0x8a91)
    ldi r23,hi8(0x8a91)
    add r22,r24
    adc r23,r1
    call spy_data_read
    tst r25
    brne .Ldraw_bad
    rjmp .Ldraw_single
.Ldraw_single_30:
    subi r24,0x30
    rjmp .Ldraw_single
.Ldraw_single_40:
    subi r24,0x40
.Ldraw_single:
    call .Lrecord
.Ldraw_return:
    pop r17
    pop r16
    ret
.Ldraw_bad:
    ldi r24,1
    rjmp .Ldraw_return

/* $8AC7: ASL is eight-bit, then absolute indexed pointer reads, not a
 * directory of native code addresses. The selected pointer remains in $6E/F. */
.Lrecord:
    lsl r24
    ldi r22,lo8(0xa865)
    ldi r23,hi8(0xa865)
    add r22,r24
    adc r23,r1
    call spy_data_read
    SET 0x6e,r24
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    call spy_data_read
    SET 0x6f,r24
    GET r18,0x68
    SET 0x6d,r18
    GET r18,0x67
    SET 0x6c,r18
    movw r24,r14
    ldi r22,15
    jmp spy_gfx_service_8f37

.section .text.spy_source_held_8b98,"ax",@progbits
.global spy_source_held_8b98
spy_source_held_8b98:
    ENTER
    clr r16
.Lheld_player:
    movw r28,r14
    add r28,r16
    adc r29,r1
    ldd r18,Y+0x1d
    sbrs r18,7
    rjmp .Lheld_next
    ldd r18,Y+0x2a
    SET 0x0d,r18
    tst r18
    breq .Lheld_next
    cpi r18,0x0d              /* source BPL tests N after CMP, not S */
    brpl .Lheld_next
    dec r18
    lsl r18
    lsl r18
    SET 0x0d,r18
    ldd r24,Y+0x25
    SET 0x1b,r24
    call spy_direction_8990
    SET 0x1c,r24
    GET r18,0x0d
    add r24,r18               /* original ADC wraps the table index */
    ldi r22,lo8(0x8920)
    ldi r23,hi8(0x8920)
    add r22,r24
    adc r23,r1
    call spy_data_read
    SET 0x69,r24
    ldd r18,Y+0x1e
    SET 0x67,r18
    ldd r18,Y+0x1f
    tst r16
    breq .Lheld_y
    subi r18,lo8(-0x68)
.Lheld_y:
    SET 0x68,r18
    call .Ldraw
    tst r24
    brne .Lheld_return
.Lheld_next:
    subi r16,lo8(-0x20)
    cpi r16,0x40
    breq .Lheld_done
    rjmp .Lheld_player
.Lheld_done:
    clr r24
.Lheld_return:
    LEAVE

.section .text.spy_source_player_9b82,"ax",@progbits
.global spy_source_player_9b82,spy_source_player_9b9b
spy_source_player_9b82:
    ENTER
    clr r16
    rjmp .Lplayer
spy_source_player_9b9b:
    ENTER
    ldi r16,0x20
.Lplayer:
    movw r28,r14
    add r28,r16
    adc r29,r1
    ldd r18,Y+0x35
    SET 0x67,r18
    ldd r18,Y+0x36
    SET 0x68,r18
    ldd r18,Y+0x31
    SET 0x69,r18
    ldd r18,Y+0x1d
    sbrs r18,7
    rjmp .Lplayer_inactive
    call .Ldraw
    LEAVE
.Lplayer_inactive:
    clr r24
    LEAVE

.section .text.spy_source_project_9bb4,"ax",@progbits
.global spy_source_project_9bb4
spy_source_project_9bb4:
    ENTER
    GET r18,0x8b
    GET r19,0x1e
    SET 0x35,r19
    GET r19,0x1f
    cpi r18,1
    brne .Lproject_first
    subi r19,lo8(-0x68)
.Lproject_first:
    SET 0x36,r19
    GET r19,0x3e
    SET 0x55,r19
    GET r19,0x3f
    cpi r18,2
    breq .Lproject_second
    subi r19,lo8(-0x68)
.Lproject_second:
    SET 0x56,r19
    clr r24
    LEAVE
