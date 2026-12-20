/* Opaque nametable patches become temporary background-cache tiles. Restore
 * the original IDs before returning to the streamer. Drawing and history
 * retain the original object snapshot and dirty rectangles.
 * Private ABI: bake clobbers r13..r17, Y and scratch, before renderer setup;
 * unbake clobbers only scratch. GPL-3.0-or-later. */
.section .text.renderer_bake,"ax",@progbits
.type renderer_bake,@function
renderer_bake:
    clr r13
    ldi r28,lo8(objects)
    ldi r29,hi8(objects)
    ldi r26,lo8(renderer_baked_tiles)
    ldi r27,hi8(renderer_baked_tiles)
    lds r16,draw_opaque_count
    tst r16
    brne .Lbake_object
    rjmp .Lbake_done
.Lbake_object:
    ldd r17,Y+4
    cpi r17,OPAQUE_SPRITE_FIRST
    brsh .+2
    rjmp .Lbake_done
    ldd r18,Y+3
    cpi r18,16
    breq .+2
    rjmp .Lbake_done
    ldd r19,Y+1
    mov r18,r19
    andi r18,15
    breq .+2
    rjmp .Lbake_done
    /* A clipped left edge still identifies the same aligned source tile. */
    mov r30,r17
    subi r30,OPAQUE_SPRITE_FIRST
    ldi r20,lo8(OPAQUE_SPRITE_OFFSET)
    sbrc r30,0
    subi r20,128
    mov r30,r13
    clr r31
    lsl r30
    rol r31
    subi r30,lo8(-(object_offsets))
    sbci r31,hi8(-(object_offsets))
    ld r18,Z
    sub r18,r20
    ld r20,Y
    sub r20,r18
    andi r20,7
    breq .+2
    rjmp .Lbake_done
    ld r20,Y
    lsr r20
    lsr r20
    lsr r20
    cpi r20,24
    brlo .Lbake_slot
    subi r20,24
.Lbake_slot:
    swap r19
    andi r19,15
    ldi r18,24
    mul r19,r18
    add r20,r0
    clr r1
    ldi r30,lo8(background_cache)
    ldi r31,hi8(background_cache)
    add r30,r20
    adc r31,r1
    ld r18,Z
    st X+,r20
    st X+,r18
    st Z,r17
    adiw r28,5
    inc r13
    cp r13,r16
    brlo .Lbake_object
.Lbake_done:
    sts renderer_baked_count,r13
    ret
.size renderer_bake,.-renderer_bake

.type renderer_unbake,@function
renderer_unbake:
    lds r18,renderer_baked_count
    tst r18
    breq .Lunbake_done
    ldi r26,lo8(renderer_baked_tiles)
    ldi r27,hi8(renderer_baked_tiles)
    mov r19,r18
    lsl r19
    add r26,r19
    adc r27,r1
.Lunbake_tile:
    ld r19,-X
    ld r20,-X
    ldi r30,lo8(background_cache)
    ldi r31,hi8(background_cache)
    add r30,r20
    adc r31,r1
    st Z,r19
    dec r18
    brne .Lunbake_tile
.Lunbake_done:
    ret
.size renderer_unbake,.-renderer_unbake

.section .bss.renderer_baked,"aw",@nobits
renderer_baked_count: .space 1
renderer_baked_tiles: .space 32
.section .text.renderer_compose,"ax",@progbits
