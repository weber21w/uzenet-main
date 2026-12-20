/* Cold room construction. Workspace overlays the sprite cache before its
 * initialization; no additional resident SRAM. Source BG tiles retain their
 * two-bit color numbers and per-cell palette/priority attributes. */
#include <avr/io.h>
#include "../data/gbc/live/config.inc"
.set .Lscene,gbc_cache+1024
.section .text.gbc_room_video_init,"ax",@progbits
.global gbc_room_video_init,gbc_room_video_maps_ready,gbc_room_video_ready
gbc_room_video_init:
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    call gbc_room_state_init
    ldi r30,lo8(gbc_scene_map)
    ldi r31,hi8(gbc_scene_map)
    ldi r26,lo8(.Lscene)
    ldi r27,hi8(.Lscene)
    ldi r24,lo8(720)
    ldi r25,hi8(720)
.Lcopy_scene:
    lpm r18,Z+
    st X+,r18
    sbiw r24,1
    brne .Lcopy_scene
    ldi r24,GBC_START_ROOM0
    clr r22
    call gbc_room_build
    ldi r28,lo8(.Lscene)
    ldi r29,hi8(.Lscene)
    rcall .Lcopy_view
    ldi r24,GBC_START_ROOM1
    ldi r22,1
    call gbc_room_build
    ldi r28,lo8(.Lscene+360)
    ldi r29,hi8(.Lscene+360)
    rcall .Lcopy_view
gbc_room_video_maps_ready:
    /* Preserve shared world nibbles and room records for later room jobs.
     * Low SPI $6000 is beyond the resident glyph dictionary. */
    clr r24
    ldi r22,0
    ldi r23,0x60
    ldi r20,lo8(gbc_room_world)
    ldi r21,hi8(gbc_room_world)
    ldi r18,lo8(432)
    ldi r19,hi8(432)
    call SpiRamWriteFrom
    clr r12
    clr r13
    clr r14
    clr r15
.Lscene_cell:
    movw r30,r12
    lsl r30
    rol r31
    subi r30,lo8(-(.Lscene))
    sbci r31,hi8(-(.Lscene))
    ld r24,Z+
    ld r22,Z
    mov r16,r22
    call gbc_room_expand_tile
    movw r30,r12
    subi r30,lo8(-(attributes))
    sbci r31,hi8(-(attributes))
    andi r16,0x87
    st Z,r16
    clr r24
    movw r22,r14
    ldi r20,lo8(gbc_sprite)
    ldi r21,hi8(gbc_sprite)
    ldi r18,40
    clr r19
    call SpiRamWriteFrom
    ldi r18,40
    add r14,r18
    adc r15,r1
    ldi r18,1
    add r12,r18
    adc r13,r1
    ldi r18,lo8(360)
    cp r12,r18
    ldi r18,hi8(360)
    cpc r13,r18
    brne .Lscene_cell
gbc_room_video_ready:
    pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    ret
/* 32-column source planes -> 16-column play area of 20-column display. */
.Lcopy_view:
    ldi r26,lo8(gbc_room_tiles)
    ldi r27,hi8(gbc_room_tiles)
    ldi r30,lo8(gbc_room_attrs)
    ldi r31,hi8(gbc_room_attrs)
    ldi r20,9
.Lcopy_view_row:
    ldi r21,16
.Lcopy_view_cell:
    ld r18,X+
    st Y+,r18
    ld r18,Z+
    st Y+,r18
    dec r21
    brne .Lcopy_view_cell
    adiw r26,16
    adiw r30,16
    adiw r28,8
    dec r20
    brne .Lcopy_view_row
    ret

.section .text.gbc_room_expand_tile,"ax",@progbits
.global gbc_room_expand_tile
/* Source tile r24, attr r22 -> 32 packed pixels + 8 nonzero masks.
 * Original tile flips are baked here; palette and priority stay per cell. */
gbc_room_expand_tile:
    push r16
    push r17
    push r28
    push r29
    mov r23,r22
    mov r20,r24
    clr r21
    ldi r19,4
.Ltile_offset:
    lsl r20
    rol r21
    dec r19
    brne .Ltile_offset
    sbrc r23,3
    subi r21,-16
    subi r20,lo8(-(gbc_bg_chr))
    sbci r21,hi8(-(gbc_bg_chr))
    ldi r26,lo8(gbc_sprite)
    ldi r27,hi8(gbc_sprite)
    ldi r28,lo8(gbc_sprite+32)
    ldi r29,hi8(gbc_sprite+32)
    clr r18
.Lexpand_row:
    mov r19,r18
    sbrc r23,6
    com r19
    andi r19,7
    lsl r19
    movw r30,r20
    add r30,r19
    adc r31,r1
    lpm r24,Z+
    lpm r25,Z
    sbrs r23,5
    rjmp .Lexpand_ordered
    mov r30,r24
    ldi r31,hi8(.Lreverse4)
    lpm r24,Z
    mov r30,r25
    lpm r25,Z
    mov r19,r24
    mov r24,r25
    mov r25,r19
.Lexpand_ordered:
    mov r30,r24
    ldi r31,hi8(.Lmask4)
    lpm r17,Z
    swap r17
    mov r30,r25
    lpm r19,Z
    or r17,r19
    st Y+,r17
    mov r16,r24
    rcall .Lexpand_four
    mov r16,r25
    rcall .Lexpand_four
    inc r18
    cpi r18,8
    brne .Lexpand_row
    pop r29
    pop r28
    pop r17
    pop r16
    ret
.Lexpand_four:
    mov r30,r16
    swap r30
    andi r30,15
    ldi r31,hi8(.Lexpand2)
    lpm r19,Z
    st X+,r19
    mov r30,r16
    andi r30,15
    lpm r19,Z
    st X+,r19
    ret
.section .progmem.gbc_room_expand_tables,"a",@progbits
.balign 256
.Lmask4:
    .set .Ltable_n,0
    .rept 256
    .byte (((.Ltable_n & 192)!=0)&1)*8+(((.Ltable_n & 48)!=0)&1)*4+(((.Ltable_n & 12)!=0)&1)*2+(((.Ltable_n & 3)!=0)&1)
    .set .Ltable_n,.Ltable_n+1
    .endr
.Lreverse4:
    .set .Ltable_n,0
    .rept 256
    .byte ((.Ltable_n & 3)<<6)|((.Ltable_n & 12)<<2)|((.Ltable_n & 48)>>2)|((.Ltable_n & 192)>>6)
    .set .Ltable_n,.Ltable_n+1
    .endr
.Lexpand2:
    .set .Ltable_n,0
    .rept 16
    .byte ((.Ltable_n & 12)<<2)|(.Ltable_n & 3)
    .set .Ltable_n,.Ltable_n+1
    .endr
