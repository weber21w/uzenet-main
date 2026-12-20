/* Cold native world/room reconstruction vs original-ROM vectors. */
#include <avr/io.h>
#include "../data/gbc/rooms/config.inc"
#include "../data/gbc/rooms/vectors.inc"
.macro FAIL_NE
    breq .Lok\@
    rjmp gbc_rooms_test_failure
.Lok\@:
.endm
.macro START kind,table
    ldi r18,\kind
    sts gbc_rooms_test_kind,r18
    ldi r30,lo8(\table)
    ldi r31,hi8(\table)
    clr r12
    clr r13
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
    brsh .Lnext\@
    rjmp \target
.Lnext\@:
.endm
.section .bss
.global gbc_room_tiles,gbc_room_attrs,gbc_room_world,gbc_room_records,gbc_room_coords
.global gbc_room_special,gbc_room_doors,gbc_room_kind,gbc_room_view,gbc_room_fault,gbc_rooms_test_kind
gbc_room_tiles: .skip 288
gbc_room_attrs: .skip 288
gbc_room_world: .skip 336
gbc_room_records: .skip GBC_ROOM_RECORD_COUNT*16
gbc_room_coords: .skip 3
gbc_room_special: .skip 5
gbc_room_doors: .skip 4
gbc_room_kind: .skip 1
gbc_room_view: .skip 1
gbc_room_fault: .skip 1
gbc_rooms_test_kind: .skip 1
.section .progmem.gbc_rooms_vectors,"a",@progbits
lookup_vectors: .incbin "../data/gbc/rooms/lookup-vectors.bin"
door_vectors: .incbin "../data/gbc/rooms/door-vectors.bin"
room_vectors: .incbin "../data/gbc/rooms/room-vectors.bin"
primitive_vectors: .incbin "../data/gbc/rooms/primitive-vectors.bin"
.section .text.main,"ax",@progbits
.global main,gbc_rooms_test_done,gbc_rooms_test_failure
main:
    cli
    call gbc_room_state_init
    START 1,lookup_vectors
.Llookup:
    lpm r24,Z+
    lpm r22,Z+
    lpm r20,Z+
    lpm r10,Z+
    lpm r11,Z+
    lpm r7,Z+
    movw r14,r30
    call gbc_room_index
    cp r24,r10
    FAIL_NE
    cp r25,r11
    FAIL_NE
    call gbc_room_lookup
    cp r24,r7
    FAIL_NE
    NEXT GBC_ROOM_LOOKUP_VECTORS,.Llookup
    START 2,door_vectors
.Ldoor:
    movw r14,r30
    call gbc_room_state_init
    movw r30,r14
    lpm r8,Z+
    lpm r9,Z+
    lpm r2,Z+
    lpm r3,Z+
    lpm r4,Z+
    lpm r5,Z+
    sts gbc_room_doors,r2
    sts gbc_room_doors+1,r3
    sts gbc_room_doors+2,r4
    sts gbc_room_doors+3,r5
    lpm r10,Z+
    lpm r11,Z+
    lpm r6,Z+
    movw r14,r30
    movw r24,r8
    call gbc_room_save_doors
    ldi r26,lo8(gbc_room_world)
    ldi r27,hi8(gbc_room_world)
    add r26,r8
    adc r27,r9
    ld r18,X+
    cp r18,r10
    FAIL_NE
    ld r18,X
    cp r18,r11
    FAIL_NE
    adiw r26,11
    ld r18,X
    cp r18,r6
    FAIL_NE
    call gbc_room_load_doors
    lds r18,gbc_room_doors
    cp r18,r2
    FAIL_NE
    lds r18,gbc_room_doors+1
    cp r18,r3
    FAIL_NE
    lds r18,gbc_room_doors+2
    cp r18,r4
    FAIL_NE
    lds r18,gbc_room_doors+3
    cp r18,r5
    FAIL_NE
    NEXT GBC_ROOM_DOOR_VECTORS,.Ldoor
    START 3,room_vectors
.Lroom:
    lpm r18,Z+
    sts gbc_room_kind,r18
    lpm r18,Z+
    sts gbc_room_view,r18
    ldi r26,lo8(gbc_room_doors)
    ldi r27,hi8(gbc_room_doors)
    ldi r18,4
.Ldoor_copy:
    lpm r19,Z+
    st X+,r19
    dec r18
    brne .Ldoor_copy
    ldi r26,lo8(gbc_room_special)
    ldi r27,hi8(gbc_room_special)
    ldi r18,5
.Lspecial_copy:
    lpm r19,Z+
    st X+,r19
    dec r18
    brne .Lspecial_copy
    movw r14,r30
    call gbc_room_paint
    movw r30,r14
    ldi r26,lo8(gbc_room_tiles)
    ldi r27,hi8(gbc_room_tiles)
    ldi r24,lo8(576)
    ldi r25,hi8(576)
.Lcompare:
    lpm r18,Z+
    ld r19,X+
    cp r18,r19
    FAIL_NE
    sbiw r24,1
    brne .Lcompare
    lds r18,gbc_room_fault
    tst r18
    FAIL_NE
    movw r14,r30
    NEXT GBC_ROOM_VECTORS,.Lroom
    START 4,primitive_vectors
.Lprimitive:
    lpm r8,Z+
    lpm r9,Z+
    lpm r18,Z+
    sts gbc_room_view,r18
    ldi r26,lo8(gbc_room_special)
    ldi r27,hi8(gbc_room_special)
    ldi r18,5
.Lprimitive_special:
    lpm r19,Z+
    st X+,r19
    dec r18
    brne .Lprimitive_special
    movw r14,r30
    ldi r30,lo8(gbc_room_record_seeds+5*16+8)
    ldi r31,hi8(gbc_room_record_seeds+5*16+8)
    ldi r26,lo8(gbc_room_coords)
    ldi r27,hi8(gbc_room_coords)
    .rept 3
    lpm r18,Z+
    st X+,r18
    .endr
    ldi r26,lo8(gbc_room_tiles)
    ldi r27,hi8(gbc_room_tiles)
    ldi r24,lo8(288)
    ldi r25,hi8(288)
    ldi r18,255
.Lprimitive_clear_tiles:
    st X+,r18
    sbiw r24,1
    brne .Lprimitive_clear_tiles
    ldi r24,lo8(288)
    ldi r25,hi8(288)
.Lprimitive_clear_attrs:
    st X+,r1
    sbiw r24,1
    brne .Lprimitive_clear_attrs
    mov r24,r8
    mov r22,r9
    call gbc_room_primitive
    rcall .Lcrc32
    movw r30,r14
    .irp reg,4,5,6,7
    lpm r18,Z+
    cp r18,r\reg
    FAIL_NE
    .endr
    movw r14,r30
    NEXT GBC_ROOM_PRIMITIVE_VECTORS,.Lprimitive
    sts gbc_rooms_test_kind,r1
gbc_rooms_test_done:
    rjmp gbc_rooms_test_done
gbc_rooms_test_failure:
    rjmp gbc_rooms_test_failure
/* Test-only CRC32 of both source room planes. Room cases above compare every
 * byte; this compact check also covers every primitive/alternate/view/variant. */
.Lcrc32:
    ldi r18,255
    mov r4,r18
    mov r5,r18
    mov r6,r18
    mov r7,r18
    ldi r26,lo8(gbc_room_tiles)
    ldi r27,hi8(gbc_room_tiles)
    ldi r24,lo8(576)
    ldi r25,hi8(576)
.Lcrc_byte:
    ld r18,X+
    eor r4,r18
    ldi r19,8
.Lcrc_bit:
    lsr r7
    ror r6
    ror r5
    ror r4
    brcc .Lcrc_next
    ldi r18,0x20
    eor r4,r18
    ldi r18,0x83
    eor r5,r18
    ldi r18,0xb8
    eor r6,r18
    ldi r18,0xed
    eor r7,r18
.Lcrc_next:
    dec r19
    brne .Lcrc_bit
    sbiw r24,1
    brne .Lcrc_byte
    com r4
    com r5
    com r6
    com r7
    ret
