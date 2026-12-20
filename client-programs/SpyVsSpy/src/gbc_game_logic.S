/* Native locomotion slice from the supplied GBC ROM.
 * Correctness contract: actor bytes at source routine boundaries, not SM83
 * instruction timing. Collision/action/AI/world prefix services are pending.
 * Parent actors retain original offsets in a compact 64-byte native record.
 * ROM: 21dff6ecc8628075838e84f13977a1cc172e94188868e13ccca5a1e6f193920f */
#include <avr/io.h>
#include "../data/gbc/logic/layout.inc"
.section .bss
.global gbc_actors,gbc_held,gbc_pressed,gbc_reset,gbc_logic_fault
.global gbc_logic_fields,gbc_logic_ticks,gbc_logic_phase
.global gbc_pad1,gbc_pad2
gbc_actors: .skip 128
gbc_held: .skip 2
gbc_pressed: .skip 2
gbc_reset: .skip 1
gbc_logic_fault: .skip 1
gbc_logic_fields: .skip 2
gbc_logic_ticks: .skip 2
gbc_logic_phase: .skip 1
gbc_pad1: .skip 2
gbc_pad2: .skip 2
#include "../data/gbc/logic/tables.inc"
.section .text.gbc_pad_to_source,"ax",@progbits
.global gbc_pad_to_source
/* Uzebox SNES r25:r24 -> original held byte r24. X/Y/shoulders are ignored. */
gbc_pad_to_source:
    clr r18
    bst r25,0
    bld r18,0
    bst r24,0
    bld r18,1
    bst r24,2
    bld r18,2
    bst r24,3
    bld r18,3
    bst r24,7
    bld r18,4
    bst r24,6
    bld r18,5
    bst r24,4
    bld r18,6
    bst r24,5
    bld r18,7
    mov r24,r18
    ret
.section .text.gbc_input_update,"ax",@progbits
.global gbc_input_update
/* 00:07D5..080B and 00:0D05 input edges. r22=player, r24=source held.
 * The software-reset chord becomes an explicit request for the future
 * frontend instead of jumping to the GBC reset vector. */
gbc_input_update:
    ldi r30,lo8(gbc_held)
    ldi r31,hi8(gbc_held)
    add r30,r22
    adc r31,r1
    ld r18,Z
    eor r18,r24
    and r18,r24
    st Z,r24
    subi r30,lo8(-(gbc_pressed-gbc_held))
    sbci r31,hi8(-(gbc_pressed-gbc_held))
    st Z,r18
    andi r24,15
    cpi r24,15
    brne .Linput_done
    ldi r18,1
    sts gbc_reset,r18
.Linput_done:
    ret
.section .text.gbc_route_input,"ax",@progbits
.global gbc_route_input
/* 00:3EBF dispatch; Y=actor. Native local controller two replaces the link
 * endpoint at source type 2. Source type 1 is AI and remains unsupported. */
gbc_route_input:
    ld r18,Y
    sbrs r18,7
    ret
    ldd r18,Y+1
    cpi r18,3
    breq .Lroute_done
    tst r18
    breq .Lroute_first
    cpi r18,2
    brne .Llogic_unsupported
    lds r18,gbc_held+1
    lds r19,gbc_pressed+1
    rjmp .Lroute_store
.Lroute_first:
    lds r18,gbc_held
    lds r19,gbc_pressed
.Lroute_store:
    std Y+3,r18
    std Y+4,r19
.Lroute_done:
    ret
.Llogic_unsupported:
    ldi r18,1
    sts gbc_logic_fault,r18
    ret
.section .text.gbc_walk_tail,"ax",@progbits
.global gbc_walk_tail
/* 01:4116..4161 / 4197..41C5. Pending dispatcher prefix services are not
 * replaced with invented collision or combat rules. Y points at the actor. */
gbc_walk_tail:
    ld r18,Y
    sbrs r18,7
    ret
    sbrc r18,4
    ret
    ldd r19,Y+2
    cpi r19,2
    brsh .Lwalk_unsupported
    ldd r24,Y+3
    swap r24
    andi r24,15
    ldi r30,lo8(gbc_direction_table)
    ldi r31,hi8(gbc_direction_table)
    add r30,r24
    adc r31,r1
    lpm r24,Z
    cpi r24,255
    breq .Lwalk_none
    ldd r20,Y+5
    tst r19
    brne .Lwalking_direction
    sbrs r18,5
    rjmp .Lbegin_walk
    cp r24,r20
    breq .Lwalk_done
    std Y+5,r24
    call gbc_set_animation
    ld r18,Y
    andi r18,223
    st Y,r18
    ret
.Lwalking_direction:
    cp r24,r20
    breq .Lwalk_done
.Lbegin_walk:
    std Y+5,r24
    subi r24,252
    call gbc_set_animation
    ldi r18,1
    std Y+2,r18
    ret
.Lwalk_none:
    andi r18,223
    st Y,r18
    tst r19
    breq .Lwalk_done
    ldd r24,Y+5
    call gbc_set_animation
    std Y+2,r1
.Lwalk_done:
    ret
.Lwalk_unsupported:
    ldi r18,1
    sts gbc_logic_fault,r18
    ret
.section .text.gbc_set_animation,"ax",@progbits
.global gbc_set_animation
/* 00:25D1/2755/2760. Initial locomotion records use source graphics kinds
 * 5 (white spy with knife) and 21 (black spy with knife). */
gbc_set_animation:
    ld r18,Y
    sbrs r18,6
    rjmp .Lanim_kind_ready
    ldd r19,Y+0x23
    ori r19,16
    std Y+0x23,r19
.Lanim_kind_ready:
    std Y+0x11,r24
    lsl r24
    ldi r30,lo8(gbc_move_roots)
    ldi r31,hi8(gbc_move_roots)
    add r30,r24
    adc r31,r1
    lpm r22,Z+
    lpm r23,Z
    std Y+0x1c,r22
    std Y+0x1d,r23
    ldi r19,4
    std Y+0x1e,r19
    std Y+0x1f,r1
    std Y+0x20,r1
    std Y+0x21,r1
    ldi r19,255
    std Y+0x2a,r19
    std Y+0x2b,r19
    ldd r19,Y+0x10
    ori r19,1
    std Y+0x10,r19
    ret
.section .text.gbc_animation_update,"ax",@progbits
.global gbc_animation_update
/* 00:27B0..27FE, 28B8..28BF, 2977..2993. The source locomotion record
 * grammar is F0 graphics-ID, signed dx, signed dy, duration; FE repeats.
 * Other animation opcodes fail explicitly rather than becoming silent NOPs. */
gbc_animation_update:
    ld r18,Y
    sbrs r18,7
    ret
    sbrc r18,4
    ret
    ldd r18,Y+0x10
    sbrs r18,7
    ret
    sbrs r18,0
    ret
    ldd r18,Y+0x21
    tst r18
    breq .Lanim_record
    dec r18
    std Y+0x21,r18
    rjmp .Lanim_integrate
.Lanim_record:
    ldd r22,Y+0x1c
    ldd r23,Y+0x1d
    movw r30,r22
    subi r30,lo8(0x4155)
    sbci r31,hi8(0x4155)
    ldi r18,lo8(gbc_move_records)
    ldi r19,hi8(gbc_move_records)
    add r30,r18
    adc r31,r19
    lpm r18,Z+
    cpi r18,254
    brne .Lanim_parse
    ldd r24,Y+0x11
    call gbc_set_animation
    rjmp .Lanim_record
.Lanim_parse:
    cpi r18,240
    brne .Lanim_unsupported
    lpm r24,Z+
    lpm r19,Z+
    std Y+0x1f,r19
    lpm r19,Z+
    std Y+0x20,r19
    lpm r19,Z+
    dec r19
    std Y+0x21,r19
    subi r22,lo8(-5)
    sbci r23,hi8(-5)
    std Y+0x1c,r22
    std Y+0x1d,r23
    ldd r19,Y+0x24
    cp r19,r24
    breq .Lanim_integrate
    call gbc_set_graphics
.Lanim_integrate:
    /* 2977 saves previous positions before the signed 16-bit additions. */
    ldd r18,Y+0x12
    ldd r19,Y+0x13
    std Y+0x14,r18
    std Y+0x15,r19
    ldd r20,Y+0x1f
    clr r21
    sbrc r20,7
    ser r21
    add r18,r20
    adc r19,r21
    std Y+0x12,r18
    std Y+0x13,r19
    ldd r18,Y+0x16
    ldd r19,Y+0x17
    std Y+0x18,r18
    std Y+0x19,r19
    ldd r20,Y+0x20
    clr r21
    sbrc r20,7
    ser r21
    add r18,r20
    adc r19,r21
    std Y+0x16,r18
    std Y+0x17,r19
    ret
.Lanim_unsupported:
    ldi r18,2
    sts gbc_logic_fault,r18
    ret
.section .text.gbc_graphics_update,"ax",@progbits
.global gbc_graphics_update,gbc_set_graphics
/* 00:20E5/2100/2137 source graphics animation state, including its original
 * bank/address cursor. Glyph art and OAM templates are converted offline. */
gbc_set_graphics:
    std Y+0x24,r24
    ldi r18,255
    std Y+0x22,r18
    std Y+0x2a,r18
    std Y+0x2b,r18
    std Y+0x28,r1
    rcall .Lgfx_root
    std Y+0x25,r22
    std Y+0x26,r23
    std Y+0x27,r20
    ret
.Lgfx_root:
    lsl r24
    ldd r18,Y+0x23
    cpi r18,5
    brne .Lgfx_root_black
    ldi r30,lo8(gbc_gfx_roots_5)
    ldi r31,hi8(gbc_gfx_roots_5)
    ldi r20,GBC_GFX_BANK_5
    rjmp .Lgfx_root_read
.Lgfx_root_black:
    ldi r30,lo8(gbc_gfx_roots_21)
    ldi r31,hi8(gbc_gfx_roots_21)
    ldi r20,GBC_GFX_BANK_21
.Lgfx_root_read:
    add r30,r24
    adc r31,r1
    lpm r22,Z+
    lpm r23,Z
    ret
gbc_graphics_update:
    ldd r18,Y+0x22
    tst r18
    breq .Lgfx_done
    ldd r18,Y+0x28
    tst r18
    breq .Lgfx_record
    dec r18
    std Y+0x28,r18
    ret
.Lgfx_record:
    ldd r22,Y+0x25
    ldd r23,Y+0x26
    movw r30,r22
    ldd r18,Y+0x23
    cpi r18,5
    brne .Lgfx_record_black
    subi r30,lo8(GBC_GFX_BASE_5)
    sbci r31,hi8(GBC_GFX_BASE_5)
    ldi r18,lo8(gbc_gfx_records_5)
    ldi r19,hi8(gbc_gfx_records_5)
    add r30,r18
    adc r31,r19
    rjmp .Lgfx_record_read
.Lgfx_record_black:
    subi r30,lo8(GBC_GFX_BASE_21)
    sbci r31,hi8(GBC_GFX_BASE_21)
    ldi r18,lo8(gbc_gfx_records_21)
    ldi r19,hi8(gbc_gfx_records_21)
    add r30,r18
    adc r31,r19
.Lgfx_record_read:
    lpm r18,Z+
    lpm r19,Z
    subi r22,lo8(-2)
    sbci r23,hi8(-2)
    std Y+0x25,r22
    std Y+0x26,r23
    tst r18
    breq .Lgfx_end
    cpi r18,255
    brne .Lgfx_image
    ldd r24,Y+0x24
    rcall .Lgfx_root
    std Y+0x25,r22
    std Y+0x26,r23
    std Y+0x27,r20
    rjmp .Lgfx_record
.Lgfx_image:
    dec r18
    std Y+0x28,r18
    std Y+0x29,r19
.Lgfx_done:
    ret
.Lgfx_end:
    std Y+0x22,r1
    ret
