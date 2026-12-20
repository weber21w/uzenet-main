/* Native map sprites $DBEB..$DCD2 and submission order $9B55..$9B81.
 * r25:r24 = loaded source zero-page base. Return r24=0 or graphics error.
 * r2-r17/Y preserved; no extra persistent SRAM. Original map buffers remain
 * canonical source RAM and all graphics/input boundaries use native services.
 * This is source state semantics; original work/NMI timing is still pending.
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
    push r12
    push r13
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
    pop r13
    pop r12
    ret
.endm
.macro MAP_OR address
    ldi r22,lo8(\address)
    ldi r23,hi8(\address)
    add r22,r17
    adc r23,r1
    call spy_data_read
    or r12,r24
.endm

.section .text.spy_source_map_dbeb,"ax",@progbits
.global spy_source_map_dbeb
spy_source_map_dbeb:
    ENTER
    clr r16
    call .Lmap_player
    tst r24
    brne .Lmap_return
    ldi r16,0x20
    call .Lmap_player
.Lmap_return:
    LEAVE

.Lmap_player:
    movw r28,r14
    add r28,r16
    adc r29,r1
    ldd r18,Y+0x2a
    cpi r18,13
    breq .Lmap_active
    clr r24
    ret
.Lmap_active:
    clr r17
    ldd r18,Y+0x24
    tst r18
    breq .Lmap_floor
    ldi r17,35
.Lmap_floor:
    SET 0x8d,r1
.Lmap_row:
    SET 0x8c,r1
.Lmap_cell:
    mov r12,r1
    /* Exact original absolute-indexed OR order at $DC17..$DC26. */
    MAP_OR 0x06cd
    MAP_OR 0x063d
    MAP_OR 0x0685
    MAP_OR 0x05f5
    MAP_OR 0x05ad
    MAP_OR 0x0715
    SET 0x8e,r12
    mov r18,r12
    andi r18,15
    breq .Lmap_other_bits
    mov r18,r16
    lsr r18
    lsr r18
    lsr r18
    lsr r18
    lsr r18
    rjmp .Lmap_point
.Lmap_other_bits:
    mov r18,r12
    andi r18,0xe0
    breq .Lmap_next_cell
    ldi r18,2
.Lmap_point:
    SET 0x6f,r18
    ldi r18,0x8c
    SET 0x6e,r18
    GET r18,0x8c
    ldi r22,lo8(0xdbd2)
    ldi r23,hi8(0xdbd2)
    add r22,r18
    adc r23,r1
    call spy_data_read
    SET 0x6c,r24
    GET r18,0x8d
    ldi r22,lo8(0xdbd9)
    ldi r23,hi8(0xdbd9)
    add r22,r18
    adc r23,r1
    call spy_data_read
    tst r16
    breq .Lmap_point_y
    subi r24,lo8(-0x68)
.Lmap_point_y:
    SET 0x6d,r24
    movw r24,r14
    ldi r22,8
    call spy_gfx_service_8f37
    tst r24
    breq .Lmap_next_cell
    ret
.Lmap_next_cell:
    GET r18,0x8c
    inc r18
    SET 0x8c,r18
    inc r17
    cpi r18,7
    breq .Lmap_next_row
    rjmp .Lmap_cell
.Lmap_next_row:
    GET r18,0x8d
    inc r18
    SET 0x8d,r18
    cpi r18,5
    breq .Lmap_markers
    rjmp .Lmap_row
.Lmap_markers:
    SET 0xbb,r16
    GET r18,0x24
    GET r19,0x44
    cp r18,r19
    brne .Lmap_marker
    /* $DC57/$DC5C draw both markers when the floor bytes compare equal.
     * $DC61's PLA/TXA leaves source X=$20; no later memory effect depends
     * on the discarded saved value. Keep that original actor order. */
    clr r16
    call .Lmap_marker
    tst r24
    brne .Lmap_marker_return
    ldi r16,0x20
.Lmap_marker:
    movw r28,r14
    add r28,r16
    adc r29,r1
    ldd r18,Y+0x1d
    sbrs r18,7
    rjmp .Lmap_marker_inactive
    mov r18,r16
    lsr r18
    lsr r18
    lsr r18
    lsr r18
    lsr r18
    SET 0x6f,r18
    ldd r18,Y+0x22
    ldi r22,lo8(0xdbd2)
    ldi r23,hi8(0xdbd2)
    add r22,r18
    adc r23,r1
    call spy_data_read
    SET 0x6c,r24
    ldd r18,Y+0x23
    ldi r22,lo8(0xdbd9)
    ldi r23,hi8(0xdbd9)
    add r22,r18
    adc r23,r1
    call spy_data_read
    GET r18,0xbb
    tst r18
    breq .Lmap_marker_y
    subi r24,lo8(-0x68)
.Lmap_marker_y:
    SET 0x6d,r24
    ldi r18,0xfd
    SET 0x6e,r18
    movw r24,r14
    ldi r22,8
    jmp spy_gfx_service_8f37
.Lmap_marker_inactive:
    clr r24
.Lmap_marker_return:
    ret

.section .text.spy_source_sprites_9b55,"ax",@progbits
.global spy_source_sprites_9b55
spy_source_sprites_9b55:
    ENTER
    GET r18,0x8b
    tst r18
    breq .Lsprites_held
    GET r18,0x56
    GET r19,0x36
    cp r18,r19
    brsh .Lsprites_reverse
    rjmp .Lsprites_normal
.Lsprites_held:
    movw r24,r14
    call spy_source_held_8b98
    tst r24
    brne .Lsprites_return
.Lsprites_normal:
    GET r18,0x2a
    cpi r18,13
    breq .Lsprites_second
    movw r24,r14
    call spy_source_player_9b82
    tst r24
    brne .Lsprites_return
.Lsprites_second:
    GET r18,0x4a
    cpi r18,13
    breq .Lsprites_maps
    movw r24,r14
    call spy_source_player_9b9b
    tst r24
    brne .Lsprites_return
.Lsprites_maps:
    movw r24,r14
    call spy_source_map_dbeb
    rjmp .Lsprites_return
.Lsprites_reverse:
    movw r24,r14
    call spy_source_player_9b9b
    tst r24
    brne .Lsprites_return
    movw r24,r14
    call spy_source_player_9b82
.Lsprites_return:
    LEAVE
