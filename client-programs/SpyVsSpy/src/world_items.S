/* Native original hidden-item state and placement. No source opcode execution.
 * r25:r24=loaded source ZP; r22=actor $00/$20 for actor entries.
 * r24=status, r22=original A for $DEF3/$DEED, otherwise unspecified.
 * Preserve r2-r17/Y, r1=0. Source N-bit tests and write order are intentional.
 */
#include "source_abi.h"
.macro WACTOR
    movw r28,r14
    add r28,r16
    adc r29,r1
.endm
.macro WPUBLIC name,target
.section .text.\name,"ax",@progbits
.global \name
\name:
    SENTER
    mov r16,r22
    call \target
    SLEAVE
.endm

SPUBLIC spy_world_seed_843a,.Lseed
SPUBLIC spy_item_store_ddd5,.Lstore
SPUBLIC spy_item_store_twice_ddd2,.Lstore_twice
SPUBLIC spy_item_clear_ddff,.Lclear
SPUBLIC spy_item_untrap_de14,.Luntrap
SPUBLIC spy_item_drop_85ea,.Ldrop
WPUBLIC spy_item_trap_ddb2,.Ltrap
WPUBLIC spy_item_dirty_deb7,.Ldirty
WPUBLIC spy_inventory_add_deca,.Linventory
WPUBLIC spy_item_read_def3,.Lread
WPUBLIC spy_item_read_deed,.Lread_to_scratch
WPUBLIC spy_item_react_df72,.Lreact
WPUBLIC spy_items_react_df67,.Lreact_both
WPUBLIC spy_item_erase_dfa0,.Lerase
WPUBLIC spy_item_release_dfb9,.Lrelease
WPUBLIC spy_items_release_dfb2,.Lrelease_both

.section .text.spy_world_item_tables,"ax",@progbits
/* $DDE6 takes original A=$8D. Its ASL is an eight-bit table index. */
.Lpointer:
    lsl r24
    ldi r22,lo8(0xddf3)
    ldi r23,hi8(0xddf3)
    add r22,r24
    adc r23,r1
    call spy_data_read
    ZSET 0x91,r24
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    call spy_data_read
    ZSET 0x92,r24
    DREAD 0x057e
    mov r18,r24
    ZGET r22,0x91
    ZGET r23,0x92
    add r22,r18
    adc r23,r1
    ret

.Lstore_twice:
    call .Lstore
    tst r24
    brne .Lstore_return
.Lstore:
    ZGET r24,0x8d
    mov r18,r24
    subi r18,6
    brpl .Lstore_ok
    call .Lpointer
    ZGET r20,0x8e
    call spy_data_write
    mov r24,r25
.Lstore_return:
    ret
.Lstore_ok:
    clr r24
    ret

.Lclear:
    ZGET r24,0x8d
    mov r18,r24
    subi r18,6
    brpl .Lstore_ok
    call .Lpointer
    clr r20
    call spy_data_write
    mov r24,r25
    ret
.Luntrap:
    ZGET r24,0x8d
    mov r18,r24
    subi r18,6
    brpl .Lstore_ok
    call .Lpointer
    call spy_data_read
    tst r25
    SJNE .Ldata_error
    mov r20,r24
    andi r20,15
    call spy_data_write
    mov r24,r25
    ret
.Ldata_error:
    ldi r24,1
    ret

.Ltrap:
    ZGET r18,0x8e
    swap r18
    andi r18,0xf0
    ZSET 0x8e,r18
    ZGET r24,0x8d
    mov r18,r24
    subi r18,6
    brpl .Lstore_ok
    call .Lpointer
    call spy_data_read
    tst r25
    SJNE .Ldata_error
    mov r20,r24
    andi r20,15
    ZGET r18,0x8e
    or r20,r18
    call spy_data_write
    tst r25
    SJNE .Ldata_error
.Ldirty:
    WACTOR
    ldd r18,Y+0x39
    ori r18,128
    std Y+0x39,r18
    clr r24
    ret

.Lseed:
    ZGET r24,0x5d
    lsl r24
    ldi r22,lo8(0x846c)
    ldi r23,hi8(0x846c)
    add r22,r24
    adc r23,r1
    call spy_data_read
    ZSET 0x64,r24
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    call spy_data_read
    ZSET 0x65,r24
    clr r17
.Lseed_item:
    ldi r22,lo8(0x84ec)
    ldi r23,hi8(0x84ec)
    add r22,r17
    adc r23,r1
    call spy_data_read
    ZSET 0x8e,r24
    mov r18,r17
    lsl r18
    ZGET r22,0x64
    ZGET r23,0x65
    add r22,r18
    adc r23,r1
    call spy_data_read
    tst r25
    SJNE .Ldata_error
    mov r20,r24
    DWRITE 0x057e
    ZGET r22,0x64
    ZGET r23,0x65
    mov r18,r17
    lsl r18
    inc r18
    add r22,r18
    adc r23,r1
    call spy_data_read
    tst r25
    brne .Lseed_error
    ZSET 0x8d,r24
    call .Lstore
    tst r24
    brne .Lseed_error
    inc r17
    cpi r17,7
    brne .Lseed_item
    clr r24
.Lseed_error:
    ret

/* $DEDE low-nibble item -> document bit, then $DECA union into $E5.
 * $BB is written before looking up the source item. */
.Linventory:
    ZSET 0xbb,r16
    ZGET r18,0x8c
    andi r18,15
    cpi r18,2
    brlo .Linventory_zero
    cpi r18,6
    brsh .Linventory_zero
    ldi r22,lo8(0xded8)
    ldi r23,hi8(0xded8)
    add r22,r18
    adc r23,r1
    call spy_data_read
    rjmp .Linventory_merge
.Linventory_zero:
    clr r24
.Linventory_merge:
    ZGET r18,0xe5
    or r18,r24
    ZSET 0xe5,r18
    clr r24
    ret

.Lread_to_scratch:
    call .Lread
    tst r24
    brne .Lread_return
    ZSET 0x8c,r22
.Lread_return:
    ret
.Lread:
    WACTOR
    ldd r18,Y+0x22
    ZSET 0x0d,r18
    ldd r18,Y+0x23
    ZSET 0x0e,r18
    ldd r18,Y+0x24
    ZSET 0x0f,r18
    SCALL spy_room_index_c9ae
    ZSET 0x8d,r1
    WACTOR
    ldd r17,Y+0x32
    ldi r18,1
    clr r19
.Lread_mask:
    cp r17,r18
    breq .Lread_selected
    inc r19
    ZSET 0x8d,r19
    lsl r18
    brne .Lread_mask
    ldd r17,Y+0x33
    cpi r17,1
    breq .Lread_stair
    ZSET 0x8d,r1
    clr r22
    clr r24
    ret
.Lread_selected:
    cpi r19,6
    brsh .Lread_special
    DREAD 0x057e
    /* Unlike $DDE6, $DEF3's absolute reads leave source $91/92 intact. */
    mov r12,r24
    ZGET r18,0x8d
    lsl r18
    ldi r22,lo8(0xddf3)
    ldi r23,hi8(0xddf3)
    add r22,r18
    adc r23,r1
    call spy_data_read
    mov r17,r24
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    call spy_data_read
    mov r23,r24
    mov r22,r17
    add r22,r12
    adc r23,r1
    call spy_data_read
    mov r22,r24
    mov r24,r25
    ret
.Lread_stair:
    ldi r19,8
.Lread_special:
    mov r22,r19
    clr r24
    ret

/* $DF67 visits both actors even when invoked by the selected actor's release.
 * Preserve r16 for an enclosing original-X-preserving native routine. */
.Lreact_both:
    push r16
    clr r16
    call .Lreact
    ldi r16,32
    call .Lreact
    pop r16
    ret
.Lreact:
    WACTOR
    ldd r18,Y+0x39
    sbrs r18,7
    rjmp .Lstore_ok
    andi r18,127
    std Y+0x39,r18
    ZSET 0x0d,r16
    ldd r18,Y+0x37
    tst r18
    brne .Lreact_done
    ldi r18,2
    std Y+0x37,r18
.Lreact_done:
    clr r24
    ret

.Lerase:
    WACTOR
    ldd r20,Y+0x2b
    tst r20
    breq .Lreact_done
    DWRITE 0x057b
    ZSET 0xbb,r16
    SCALL spy_room_object_c6e4
    tst r24
    brne .Lerase_done
    WACTOR
    std Y+0x2b,r1
.Lerase_done:
    ret
.Lrelease_both:
    clr r16
    call .Lrelease
    tst r24
    brne .Lerase_done
    ldi r16,32
.Lrelease:
    WACTOR
    ldd r20,Y+0x2b
    tst r20
    breq .Lreact_done
    ldd r18,Y+0x25
    sbrs r18,5
    rjmp .Lrelease_action
    ldd r18,Y+0x1d
    sbrs r18,6
    rjmp .Lrelease_draw
    ldd r18,Y+0x32
    ldd r19,Y+0x33
    or r18,r19
    brne .Lreact_done
    rjmp .Lrelease_draw
.Lrelease_action:
    ldd r18,Y+0x26
    sbrs r18,0
    rjmp .Lreact_done
.Lrelease_draw:
    DWRITE 0x057b
    ZSET 0xbb,r16
    SCALL spy_room_object_c6e4
    tst r24
    brne .Lerase_done
    WACTOR
    ldd r18,Y+0x25
    andi r18,0xef
    std Y+0x25,r18
    std Y+0x2b,r1
    ldd r18,Y+0x26
    andi r18,0xfc
    std Y+0x26,r18
    rjmp .Lreact_both

/* $85EA searches rooms in order and slot priority 4,1,3,2,0,5. Each source
 * $8626..$86D9 success discards its own JSR return; this is a normal native
 * return on the first free eligible slot. The original search can be infinite
 * if no eligible free slot exists; callers must supply the original invariant. */
.Ldrop:
    ZGET r18,0x8c
    push r18
    call .Ldrop_search
    pop r18
    ZSET 0x8c,r18
    ret
.Ldrop_search:
    ZGET r18,0x0e
    ZGET r22,0xbc
    ZGET r23,0xbd
    add r22,r18
    adc r23,r1
    call spy_data_read
    tst r25
    SJNE .Ldrop_error
    tst r24
    brne .Ldrop_active
    rjmp .Ldrop_next_room
.Ldrop_active:
    lsl r24
    ldi r22,lo8(0xc013)
    ldi r23,hi8(0xc013)
    add r22,r24
    adc r23,r1
    call spy_data_read
    ZSET 0x8c,r24
    clr r17
.Ldrop_slot:
    ldi r30,lo8(.Ldrop_slots)
    ldi r31,hi8(.Ldrop_slots)
    add r30,r17
    adc r31,r1
    lpm r12,Z
    ldi r18,1
    mov r19,r12
    tst r19
    breq .Ldrop_mask_ready
.Ldrop_shift:
    lsl r18
    dec r19
    brne .Ldrop_shift
.Ldrop_mask_ready:
    ZGET r19,0x8c
    and r19,r18
    breq .Ldrop_next_slot
    mov r18,r12
    lsl r18
    ldi r22,lo8(0xddf3)
    ldi r23,hi8(0xddf3)
    add r22,r18
    adc r23,r1
    call spy_data_read
    mov r13,r24
    subi r22,lo8(-1)
    sbci r23,hi8(-1)
    call spy_data_read
    mov r23,r24
    mov r22,r13
    ZGET r18,0x0e
    add r22,r18
    adc r23,r1
    call spy_data_read
    tst r25
    brne .Ldrop_error
    mov r18,r24
    andi r18,15
    brne .Ldrop_next_slot
    mov r20,r24
    ZGET r18,0x0d
    andi r18,15
    or r20,r18
    call spy_data_write
    mov r24,r25
    ret
.Ldrop_next_slot:
    inc r17
    cpi r17,6
    brne .Ldrop_slot
.Ldrop_next_room:
    ZGET r18,0x0e
    inc r18
    cpi r18,70
    brne .Ldrop_set_room
    clr r18
.Ldrop_set_room:
    ZSET 0x0e,r18
    rjmp .Ldrop_search
.Ldrop_error:
    ldi r24,1
    ret
.section .progmem.spy_world_drop_priority,"a",@progbits
.Ldrop_slots: .byte 4,1,3,2,0,5
