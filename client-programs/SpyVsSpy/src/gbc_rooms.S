/* Native room-map reconstruction from original GBC routines.
 * 00:3419/343D/3457 rectangle planes, 3511/3536 table selection,
 * 385C/3880 layout lookup, 38AF/38E1 shared doors, 01:42BD/4342 layers.
 * Caller owns cold workspace; it may overlay the compositor cache while no
 * sprite compositing job is using it. Actors/items/audio are separate work. */
#include <avr/io.h>
#include "../data/gbc/rooms/config.inc"
#include "../data/gbc/rooms/data.inc"
.section .text.gbc_room_init,"ax",@progbits
.global gbc_room_state_init
gbc_room_state_init:
    ldi r30,lo8(gbc_room_door_seeds)
    ldi r31,hi8(gbc_room_door_seeds)
    ldi r26,lo8(gbc_room_world)
    ldi r27,hi8(gbc_room_world)
    ldi r24,lo8(336)
    ldi r25,hi8(336)
.Linit_doors:
    lpm r18,Z+
    st X+,r18
    sbiw r24,1
    brne .Linit_doors
    ldi r30,lo8(gbc_room_record_seeds)
    ldi r31,hi8(gbc_room_record_seeds)
    ldi r26,lo8(gbc_room_records)
    ldi r27,hi8(gbc_room_records)
    ldi r18,GBC_ROOM_RECORD_COUNT*16
.Linit_records:
    lpm r19,Z+
    st X+,r19
    dec r18
    brne .Linit_records
    ldi r26,lo8(gbc_room_special)
    ldi r27,hi8(gbc_room_special)
    ldi r18,5
.Linit_special:
    st X+,r1
    dec r18
    brne .Linit_special
    sts gbc_room_fault,r1
    ret
.section .text.gbc_room_index,"ax",@progbits
.global gbc_room_index,gbc_room_lookup
/* 00:385C: floor r24, X r22, Y r20 -> source layout offset r25:r24.
 * Preserve the original eight-bit Y*12+X intermediate before floor addition. */
gbc_room_index:
    ldi r18,84
    mul r24,r18
    movw r24,r0
    clr r1
    ldi r18,12
    mul r20,r18
    mov r18,r0
    clr r1
    add r18,r22
    add r24,r18
    adc r25,r1
    ret
/* 00:3880: valid 0..335 source layout offset -> room kind (or $FF hole). */
gbc_room_lookup:
    ldi r30,lo8(gbc_room_layout)
    ldi r31,hi8(gbc_room_layout)
    add r30,r24
    adc r31,r25
    lpm r24,Z
    ret
.section .text.gbc_room_doors,"ax",@progbits
.global gbc_room_load_doors,gbc_room_save_doors
/* Source shared nibbles. Input layout offset r25:r24; door order D,U,L,R. */
gbc_room_load_doors:
    ldi r26,lo8(gbc_room_world)
    ldi r27,hi8(gbc_room_world)
    add r26,r24
    adc r27,r25
    ld r18,X+
    mov r19,r18
    andi r18,15
    sts gbc_room_doors+2,r18
    swap r19
    andi r19,15
    sts gbc_room_doors+1,r19
    ld r18,X
    andi r18,15
    sts gbc_room_doors+3,r18
    adiw r26,11
    ld r18,X
    swap r18
    andi r18,15
    sts gbc_room_doors,r18
    ret
gbc_room_save_doors:
    ldi r26,lo8(gbc_room_world)
    ldi r27,hi8(gbc_room_world)
    add r26,r24
    adc r27,r25
    lds r18,gbc_room_doors+1
    swap r18
    andi r18,240
    lds r19,gbc_room_doors+2
    andi r19,15
    or r18,r19
    st X+,r18
    ld r18,X
    andi r18,240
    lds r19,gbc_room_doors+3
    andi r19,15
    or r18,r19
    st X,r18
    adiw r26,11
    ld r18,X
    andi r18,15
    lds r19,gbc_room_doors
    swap r19
    andi r19,240
    or r18,r19
    st X,r18
    ret
.section .text.gbc_room_primitive,"ax",@progbits
.global gbc_room_primitive
/* Raw source property ID r24, alternate r22. Copy the original tile plane,
 * then its attribute plane; the second source view ORs attribute bit 2. */
gbc_room_primitive:
    cpi r24,255
    brne .Lprimitive_valid
    ret
.Lprimitive_valid:
    cpi r24,GBC_ROOM_PRIMITIVE_COUNT
    brlo .Lprimitive_known
    rjmp .Lprimitive_bad
.Lprimitive_known:
    cpi r24,10
    brlo .Lprimitive_resolved
    cpi r24,14
    brsh .Lprimitive_resolved
    lds r18,gbc_room_special
    tst r18
    breq .Lprimitive_default
    lds r18,gbc_room_special+1
    lds r19,gbc_room_coords
    cp r18,r19
    brne .Lprimitive_default
    lds r18,gbc_room_special+2
    lds r19,gbc_room_coords+1
    cp r18,r19
    brne .Lprimitive_default
    lds r18,gbc_room_special+3
    lds r19,gbc_room_coords+2
    cp r18,r19
    brne .Lprimitive_default
    lds r18,gbc_room_special+4
    andi r18,7
    ldi r30,lo8(gbc_room_special_cycle)
    ldi r31,hi8(gbc_room_special_cycle)
    add r30,r18
    adc r31,r1
    lpm r24,Z
    rjmp .Lprimitive_resolved
.Lprimitive_default:
    ldi r24,10
.Lprimitive_resolved:
    push r28
    push r29
    ldi r18,8
    mul r24,r18
    movw r30,r0
    clr r1
    lsl r22
    lsl r22
    add r30,r22
    adc r31,r1
    ldi r18,lo8(gbc_room_primitives)
    ldi r19,hi8(gbc_room_primitives)
    add r30,r18
    adc r31,r19
    lpm r28,Z+
    lpm r29,Z+
    lpm r24,Z+
    lpm r25,Z
    ldi r30,lo8(gbc_room_rectangles)
    ldi r31,hi8(gbc_room_rectangles)
    add r30,r24
    adc r31,r25
    lpm r20,Z+
    lpm r21,Z+
    ldi r18,lo8(gbc_room_tiles)
    ldi r19,hi8(gbc_room_tiles)
    add r28,r18
    adc r29,r19
    movw r26,r28
    mov r24,r21
    ldi r23,32
    sub r23,r20
.Lprimitive_tile_row:
    mov r18,r20
.Lprimitive_tile:
    lpm r19,Z+
    st X+,r19
    dec r18
    brne .Lprimitive_tile
    add r26,r23
    adc r27,r1
    dec r24
    brne .Lprimitive_tile_row
    movw r26,r28
    subi r26,lo8(-288)
    sbci r27,hi8(-288)
    mov r24,r21
    lds r22,gbc_room_view
    lsl r22
    lsl r22
.Lprimitive_attr_row:
    mov r18,r20
.Lprimitive_attr:
    lpm r19,Z+
    or r19,r22
    st X+,r19
    dec r18
    brne .Lprimitive_attr
    add r26,r23
    adc r27,r1
    dec r24
    brne .Lprimitive_attr_row
    pop r29
    pop r28
.Lprimitive_done:
    ret
.Lprimitive_bad:
    ldi r18,1
    sts gbc_room_fault,r18
    ret
.section .text.gbc_room_paint,"ax",@progbits
.global gbc_room_paint,gbc_room_build
/* Source layer order: base 0, room-record bytes 1..4, then D/U/L/R doors.
 * Record byte 0 is metadata, not a layer. Spawns/ambient audio are separate. */
gbc_room_paint:
    push r16
    push r28
    push r29
    ldi r26,lo8(gbc_room_tiles)
    ldi r27,hi8(gbc_room_tiles)
    ldi r24,lo8(288)
    ldi r25,hi8(288)
    ldi r18,255
.Lclear_tiles:
    st X+,r18
    sbiw r24,1
    brne .Lclear_tiles
    ldi r26,lo8(gbc_room_attrs)
    ldi r27,hi8(gbc_room_attrs)
    ldi r24,lo8(288)
    ldi r25,hi8(288)
.Lclear_attrs:
    st X+,r1
    sbiw r24,1
    brne .Lclear_attrs
    rcall .Lroom_record_pointer
    ldd r18,Y+8
    sts gbc_room_coords,r18
    ldd r18,Y+9
    sts gbc_room_coords+1,r18
    ldd r18,Y+10
    sts gbc_room_coords+2,r18
    clr r24
    clr r22
    call gbc_room_primitive
    adiw r28,1
    ldi r16,4
.Lpaint_layer:
    ld r24,Y+
    clr r22
    call gbc_room_primitive
    dec r16
    brne .Lpaint_layer
    clr r16
.Lpaint_door:
    ldi r30,lo8(gbc_room_doors)
    ldi r31,hi8(gbc_room_doors)
    add r30,r16
    adc r31,r1
    ld r18,Z
    sbrs r18,0
    rjmp .Ldoor_next
    mov r22,r18
    lsr r22
    andi r22,1
    ldi r30,lo8(.Ldoor_properties)
    ldi r31,hi8(.Ldoor_properties)
    add r30,r16
    adc r31,r1
    lpm r24,Z
    call gbc_room_primitive
.Ldoor_next:
    inc r16
    ldi r18,4
    cp r16,r18
    brlo .Lpaint_door
    pop r29
    pop r28
    pop r16
    ret
.Lroom_record_pointer:
    lds r18,gbc_room_kind
    ldi r19,16
    mul r18,r19
    movw r28,r0
    clr r1
    ldi r18,lo8(gbc_room_records)
    ldi r19,hi8(gbc_room_records)
    add r28,r18
    adc r29,r19
    ret
/* Kind r24, view r22. Select the original room's spatial context and shared
 * door nibbles before painting. The checked scenario's records are seeded
 * from original execution; source new-game/random initialization is pending. */
gbc_room_build:
    cpi r24,GBC_ROOM_RECORD_COUNT
    brsh .Lbuild_bad
    sts gbc_room_kind,r24
    sts gbc_room_view,r22
    push r28
    push r29
    rcall .Lroom_record_pointer
    ldd r24,Y+8
    ldd r22,Y+9
    ldd r20,Y+10
    call gbc_room_index
    call gbc_room_load_doors
    pop r29
    pop r28
    jmp gbc_room_paint
.Lbuild_bad:
    ldi r18,2
    sts gbc_room_fault,r18
    ret
.section .progmem.gbc_room_door_properties,"a",@progbits
.Ldoor_properties: .byte 5,2,3,4
