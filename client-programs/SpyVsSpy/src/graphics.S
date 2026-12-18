/* Native source graphics submission: $8F37 and $8FF2..$92F2, plus HUD $8407.
 * Public ABI: r25:r24 = loaded source zero-page base. Service $8F37 also
 * takes r22=selector. Returns 0 success, 1 invalid data pointer, 2 unsupported
 * selector/block command, or a nonzero scheduler callback error.
 * All game data comes from source RAM or the ROM-derived cached PRG.
 * r2-r17/Y preserved, r1=0. Other call-clobbered registers/flags may change.
 *
 * Required scheduler interfaces (no default implementations):
 * spy_gfx_wait(r24): 1=tile queue nonempty, 2=attribute request outstanding.
 *   Advance original work/interrupt time and return with the working set
 *   coherent. Return r24=0 or error; preserve call-saved regs incl r15:r14.
 * spy_gfx_sample(): r24=NES pad1, r22=NES pad2, r20=port2 expansion bits.
 *   Return the inputs for this original service boundary, preserving r2-r17/Y.
 *
 * Service 0 uses palettes.S and its explicit original busy-loop callback.
 * OAM publication here has exact RAM effects; source-cycle accounting and
 * interruption inside publication remain scheduler integration work. Do not
 * use one call per VSync as a replacement for original source work time.
 */
#include "state_access.h"
.macro JNE target
    breq .Lskip\@
    rjmp \target
.Lskip\@:
.endm
.macro JEQ target
    brne .Lskip\@
    rjmp \target
.Lskip\@:
.endm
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
    push r10
    push r11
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
    pop r11
    pop r10
    ret
.endm
.macro PUBLIC name,target
.section .text.\name,"ax",@progbits
.global \name
\name:
    ENTER
    call \target
    LEAVE
.endm
.section .progmem.spy_graphics,"a",@progbits
spy_gfx_targets: .incbin "../data/graphics-service-pointers.bin"
spy_gfx_blocks: .incbin "../data/graphics-block-pointers.bin"

PUBLIC spy_gfx_attribute_900e,.Lattribute
PUBLIC spy_gfx_address_9111,.Laddress
PUBLIC spy_gfx_submit_90cb,.Lsubmit
PUBLIC spy_gfx_text_9130,.Ltext
PUBLIC spy_gfx_rectangle_91bc,.Lrectangle
PUBLIC spy_gfx_flush_9104,.Lflush

.section .text.spy_gfx_service_8f37,"ax",@progbits
.global spy_gfx_service_8f37
spy_gfx_service_8f37:
    cpi r22,17
    brlo .Lservice_valid
    rjmp .Lservice_unsupported
.Lservice_valid:
    ENTER
    mov r16,r22
    SET 0x7a,r16
    mov r18,r16
    lsl r18
    SET 0x60,r18
    ldi r30,lo8(spy_gfx_targets)
    ldi r31,hi8(spy_gfx_targets)
    add r30,r18
    adc r31,r1
    lpm r18,Z+
    SET 0x5e,r18
    lpm r18,Z
    SET 0x5f,r18
    tst r16
    brne .Lservice_not0
    movw r24,r14
    call spy_palette_clear_8f87
    rjmp .Lservice_return
.Lservice_not0:
    cpi r16,1
    brne .Lservice_not1
    call .Lclear_attributes
    rjmp .Lservice_return
.Lservice_not1:
    cpi r16,2
    brne .Lservice_not2
    call .Lattributes_pending
    rjmp .Lservice_return
.Lservice_not2:
    cpi r16,5
    brsh .Lservice_not34
    call .Lattribute
    rjmp .Lservice_return
.Lservice_not34:
    cpi r16,7
    brsh .Lservice_not56
    call .Lpalette
    rjmp .Lservice_return
.Lservice_not56:
    cpi r16,7
    brne .Lservice_not7
    call .Lpublish_oam
    rjmp .Lservice_return
.Lservice_not7:
    cpi r16,8
    brne .Lservice_not8
    call .Lsingle_sprite
    rjmp .Lservice_return
.Lservice_not8:
    cpi r16,9
    brne .Lservice_not9
    call .Lsubmit
    rjmp .Lservice_return
.Lservice_not9:
    cpi r16,10
    brne .Lservice_not10
    call .Lflush
    rjmp .Lservice_return
.Lservice_not10:
    cpi r16,14
    brsh .Lservice_not_noop
    clr r24                     /* $0B/$0C/$0D dispatch to RTS $8FF1 */
    rjmp .Lservice_return
.Lservice_not_noop:
    cpi r16,14
    brne .Lservice_not14
    call .Ltext
    rjmp .Lservice_return
.Lservice_not14:
    cpi r16,15
    brne .Lservice_not15
    call .Lmetasprite
    rjmp .Lservice_return
.Lservice_not15:
    call .Lrectangle
.Lservice_return:
    tst r24
    brne .Lservice_done
    call spy_gfx_sample
    SET 9,r24
    SET 10,r22
    SET 11,r20
    clr r24
.Lservice_done:
    LEAVE
.Lservice_unsupported:
    ldi r24,2
    ret

.section .text.spy_gfx_helpers,"ax",@progbits
/* $900E: attributes, retaining both chained ADC carry effects and the
 * source's destructive shift of $6E. Pointer may enter page 2 for wrapped
 * out-of-range coordinates, exactly as the original arithmetic permits. */
.Lattribute:
    GET r20,0x6d
    andi r20,0xfc
    lsl r20
    GET r21,0x6c
    lsr r21
    lsr r21
    add r21,r20
    ldi r18,0x20
    adc r21,r18
    clr r23
    adc r23,r1
    inc r23
    mov r22,r21
    SET 0x6f,r22
    SET 0x70,r23
    GET r18,0x6d
    andi r18,2
    GET r19,0x6c
    andi r19,2
    lsr r19
    or r18,r19
    GET r20,0x6e
    ldi r21,0xfc
    tst r18
    breq .Lattribute_shifted
.Lattribute_shift:
    sec
    rol r21
    rol r21
    lsl r20
    lsl r20
    dec r18
    brne .Lattribute_shift
.Lattribute_shifted:
    SET 0x6e,r20
    SET 0x71,r21
    call spy_data_read
    GET r18,0x71
    and r24,r18
    or r20,r24
    call spy_data_write
    clr r24
    ret

/* $9111: $70/$71 = $2000 + row*32 + col, with 8-bit source fields. */
.Laddress:
    GET r18,0x6d
    mov r23,r18
    lsr r23
    lsr r23
    lsr r23
    andi r18,7
    lsl r18
    lsl r18
    lsl r18
    lsl r18
    lsl r18
    GET r19,0x6c
    add r18,r19
    ldi r19,0x20
    adc r23,r19
    SET 0x70,r18
    SET 0x71,r23
    clr r24
    ret

.Lflush:
    GET r18,7
    ori r18,0x10
    SET 7,r18
.Lflush_test:
    GET r18,0x81
    tst r18
    breq .Lflush_done
    ldi r24,1
    call spy_gfx_wait
    tst r24
    brne .Lflush_return
    rjmp .Lflush_test
.Lflush_done:
    SET 0x81,r1
    clr r24
.Lflush_return:
    ret

.Lclear_attributes:
    GET r18,7
    sbrs r18,3
    rjmp .Lclear_attributes_ready
    ldi r24,2
    call spy_gfx_wait
    tst r24
    brne .Lclear_attributes_return
    rjmp .Lclear_attributes
.Lclear_attributes_ready:
    ldi r22,0x20
    ldi r23,1
    clr r20
.Lclear_attributes_byte:
    call spy_data_write
    inc r22
    cpi r22,0x60
    brne .Lclear_attributes_byte
.Lattributes_pending:
    GET r18,7
    ori r18,8
    SET 7,r18
    clr r24
.Lclear_attributes_return:
    ret

/* $9059/$906F: palette copy from an original RAM/ROM data pointer. */
.Lpalette:
    ldi r17,0x10
    cpi r16,5
    breq .Lpalette_destination
    clr r17
.Lpalette_destination:
    clr r16
.Lpalette_byte:
    GET r22,0x6c
    GET r23,0x6d
    add r22,r16
    adc r23,r1
    call spy_data_read
    tst r25
    brne .Lpalette_bad
    mov r20,r24
    mov r22,r17
    add r22,r16
    ldi r23,1
    call spy_data_write
    inc r16
    cpi r16,16
    brne .Lpalette_byte
    GET r18,7
    ldi r19,2
    tst r17
    brne .Lpalette_flag
    ldi r19,4
.Lpalette_flag:
    or r18,r19
    SET 7,r18
    clr r24
    ret
.Lpalette_bad:
    ldi r24,1
    ret

/* $9085/$909A: copy staging into published OAM, then hide staging Ys. */
.Lpublish_oam:
    clr r16
.Lpublish_byte:
    mov r22,r16
    ldi r23,3
    call spy_data_read
    mov r20,r24
    ldi r23,2
    call spy_data_write
    inc r16
    brne .Lpublish_byte
    SET 0x7b,r1
    clr r22
    ldi r23,3
    ldi r20,0xf0
.Lhide_y:
    call spy_data_write
    subi r22,lo8(-4)
    brne .Lhide_y
    clr r24
    ret

/* $90A8 uses subtraction N, not an unsigned count>=64 test. */
.Lsingle_sprite:
    GET r18,0x7b
    subi r18,64
    brpl .Lsingle_done
    GET r22,0x7b
    lsl r22
    lsl r22
    ldi r23,3
    GET r20,0x6d
    dec r20
    call spy_data_write
    inc r22
    GET r20,0x6e
    call spy_data_write
    inc r22
    GET r20,0x6f
    call spy_data_write
    inc r22
    GET r20,0x6c
    call spy_data_write
    GET r18,0x7b
    inc r18
    SET 0x7b,r18
.Lsingle_done:
    clr r24
    ret

/* $90CB: queue a tile and update its source attribute quadrant. */
.Lsubmit:
    push r16
    push r17
    GET r16,0x6c
    call .Laddress
    SET 0x6c,r16
    GET r18,0x81
    cpi r18,0x30
    brne .Lsubmit_space
    call .Lflush
    tst r24
    brne .Lsubmit_return
.Lsubmit_space:
    GET r17,0x81
    ldi r22,0x53
    ldi r23,4
    add r22,r17
    adc r23,r1
    GET r20,0x70
    call spy_data_write
    subi r22,255
    sbci r23,255
    GET r20,0x71
    call spy_data_write
    subi r22,255
    sbci r23,255
    GET r20,0x6e
    call spy_data_write
    GET r18,0x6f
    SET 0x6e,r18
    call .Lattribute
    GET r18,0x81
    subi r18,lo8(-3)
    SET 0x81,r18
    clr r24
.Lsubmit_return:
    pop r17
    pop r16
    ret

/* $9130: terminated original tile text, including RAM countdown strings. */
.Ltext:
    GET r18,0x6c
    SET 0x7c,r18
    GET r18,0x6d
    SET 0x7d,r18
    GET r18,0x6e
    SET 0x7e,r18
    GET r18,0x6f
    SET 0x7f,r18
    GET r18,0x70
    SET 0x80,r18
    clr r16
.Ltext_byte:
    GET r22,0x7f
    GET r23,0x80
    add r22,r16
    adc r23,r1
    call spy_data_read
    tst r25
    brne .Ltext_bad
    cpi r24,0x80
    breq .Ltext_end
    inc r16
    SET 0x6e,r24
    GET r18,0x7c
    SET 0x6c,r18
    inc r18
    SET 0x7c,r18
    GET r18,0x7d
    SET 0x6d,r18
    GET r18,0x7e
    SET 0x6f,r18
    call .Lsubmit
    tst r24
    brne .Ltext_return
    rjmp .Ltext_byte
.Ltext_end:
    call .Lflush
    tst r24
    brne .Ltext_return
    call .Lattributes_pending
.Ltext_return:
    ret
.Ltext_bad:
    ldi r24,1
    ret

/* $916A: raw source metasprites into canonical staging, not the shared
 * internal spy_oam buffer (which currently holds source zero page). */
.Lmetasprite:
    GET r18,0x6c
    SET 0x7c,r18
    GET r18,0x6d
    SET 0x7d,r18
    GET r18,0x6e
    SET 0x7f,r18
    GET r18,0x6f
    SET 0x80,r18
.Lmeta_sprite:
    GET r18,0x7b
    cpi r18,64
    JEQ .Lmeta_done
    lsl r18
    lsl r18
    mov r17,r18
    clr r16
    call .Lmeta_read
    tst r25
    JNE .Lmeta_bad
    cpi r24,0x80
    JEQ .Lmeta_done
    GET r18,0x7c
    add r24,r18
    mov r20,r24
    mov r22,r17
    subi r22,lo8(-3)
    ldi r23,3
    call spy_data_write
    ldi r16,1
    call .Lmeta_read
    tst r25
    JNE .Lmeta_bad
    GET r18,0x7d
    add r24,r18
    dec r24
    mov r20,r24
    mov r22,r17
    ldi r23,3
    call spy_data_write
    ldi r16,2
    call .Lmeta_read
    tst r25
    JNE .Lmeta_bad
    mov r20,r24
    mov r22,r17
    subi r22,lo8(-2)
    ldi r23,3
    call spy_data_write
    ldi r16,3
    call .Lmeta_read
    tst r25
    JNE .Lmeta_bad
    mov r20,r24
    mov r22,r17
    inc r22
    ldi r23,3
    call spy_data_write
    GET r18,0x7f
    GET r19,0x80
    subi r18,lo8(-4)
    sbci r19,hi8(-4)
    SET 0x7f,r18
    SET 0x80,r19
    GET r18,0x7b
    inc r18
    SET 0x7b,r18
    rjmp .Lmeta_sprite
.Lmeta_read:
    GET r22,0x7f
    GET r23,0x80
    add r22,r16
    adc r23,r1
    jmp spy_data_read
.Lmeta_done:
    clr r24
    ret
.Lmeta_bad:
    ldi r24,1
    ret

/* $91BC/$9232..$92F2: 29 original rectangle commands. */
.Lrectangle:
    GET r18,0x6c
    SET 0x7c,r18
    GET r18,0x6d
    SET 0x7d,r18
    GET r18,0x6e
    SET 0x7f,r18
    GET r18,0x6f
    SET 0x80,r18
    GET r18,0x70
    SET 0x7e,r18
    GET r22,0x7f
    GET r23,0x80
    call spy_data_read
    tst r25
    breq .Lrectangle_command
    ldi r24,1
    ret
.Lrectangle_command:
    cpi r24,29
    brlo .Lrectangle_valid
    ldi r24,2
    ret
.Lrectangle_valid:
    SET 0x71,r24
    mov r18,r24
    lsl r18
    SET 0x60,r18
    ldi r30,lo8(spy_gfx_blocks)
    ldi r31,hi8(spy_gfx_blocks)
    add r30,r18
    adc r31,r1
    lpm r18,Z+
    SET 0x5e,r18
    lpm r18,Z
    SET 0x5f,r18
    mov r18,r24
    ldi r19,1
    mov r12,r19
    cpi r18,25
    brsh .Lrectangle_tall
.Lrectangle_width:
    cpi r18,5
    brlo .Lrectangle_height
    subi r18,5
    inc r12
    rjmp .Lrectangle_width
.Lrectangle_height:
    inc r18
    mov r13,r18
    rjmp .Lrectangle_start
.Lrectangle_tall:
    ldi r19,6
    cpi r18,27
    brlo .Lrectangle_tall_height
    ldi r19,7
.Lrectangle_tall_height:
    mov r13,r19
    sbrs r18,0                 /* even 26/28 are width 1; odd 25/27 width 2 */
    rjmp .Lrectangle_start
    inc r12
.Lrectangle_start:
    ldi r16,1
.Lrectangle_row:
    clr r17
.Lrectangle_tile:
    GET r18,0x7c
    SET 0x6c,r18
    GET r18,0x7d
    SET 0x6d,r18
    GET r22,0x7f
    GET r23,0x80
    add r22,r16
    adc r23,r1
    call spy_data_read
    tst r25
    JNE .Lrectangle_bad
    inc r16
    SET 0x6e,r24
    GET r18,0x7e
    SET 0x6f,r18
    call .Lsubmit
    tst r24
    brne .Lrectangle_return
    inc r17
    cp r17,r12
    breq .Lrectangle_row_end
    GET r18,0x7c
    inc r18
    SET 0x7c,r18
    rjmp .Lrectangle_tile
.Lrectangle_row_end:
    mov r19,r12
    dec r19
    GET r18,0x7c
    sub r18,r19
    SET 0x7c,r18
    GET r18,0x7d
    inc r18
    SET 0x7d,r18
    dec r13
    JNE .Lrectangle_row
    clr r24
.Lrectangle_return:
    ret
.Lrectangle_bad:
    ldi r24,1
    ret

.section .text.spy_gfx_hud_8407,"ax",@progbits
.global spy_gfx_hud_8407
spy_gfx_hud_8407:
    ENTER
    clr r16
.Lhud_clock:
    ldi r18,4
    SET 0x70,r18
    ldi r18,0
    tst r16
    breq .Lhud_pointer
    ldi r18,6
.Lhud_pointer:
    SET 0x6f,r18
    ldi r18,2
    SET 0x6e,r18
    ldi r18,3
    tst r16
    breq .Lhud_row
    ldi r18,0x10
.Lhud_row:
    SET 0x6d,r18
    ldi r18,0x18
    SET 0x6c,r18
    movw r24,r14
    ldi r22,14
    call spy_gfx_service_8f37
    tst r24
    brne .Lhud_return
    inc r16
    cpi r16,2
    brne .Lhud_clock
.Lhud_return:
    LEAVE

/* Original title producers. The data pointers remain source addresses in
 * the cached PRG, using the same native queue/sprite services as gameplay. */
.section .text.spy_gfx_title_background_d664,"ax",@progbits
.global spy_gfx_title_background_d664
spy_gfx_title_background_d664:
    ENTER
    clr r16
.Ltitle_bg_record:
    ldi r22,lo8(0xd68f)
    ldi r23,hi8(0xd68f)
    add r22,r16
    adc r23,r1
    call spy_data_read
    tst r24
    breq .Ltitle_bg_success
    clr r17
.Ltitle_bg_field:
    movw r26,r14
    subi r26,lo8(-0x6c)
    sbci r27,hi8(-0x6c)
    add r26,r17
    adc r27,r1
    st X,r24
    inc r17
    cpi r17,5
    breq .Ltitle_bg_draw
    inc r16
    ldi r22,lo8(0xd68f)
    ldi r23,hi8(0xd68f)
    add r22,r16
    adc r23,r1
    call spy_data_read
    rjmp .Ltitle_bg_field
.Ltitle_bg_draw:
    movw r24,r14
    ldi r22,16
    call spy_gfx_service_8f37
    tst r24
    brne .Ltitle_bg_return
    inc r16
    rjmp .Ltitle_bg_record
.Ltitle_bg_success:
    clr r24
.Ltitle_bg_return:
    LEAVE

.section .text.spy_gfx_title_sprites_d708,"ax",@progbits
.global spy_gfx_title_sprites_d708
spy_gfx_title_sprites_d708:
    ENTER
    clr r16
.Ltitle_sprite_directory:
    ldi r22,lo8(0xd733)
    ldi r23,hi8(0xd733)
    add r22,r16
    adc r23,r1
    call spy_data_read
    cpi r24,0x80
    breq .Ltitle_vs
    SET 0x17,r16
    mov r16,r24
    call .Ltitle_sprite_text
    tst r24
    brne .Ltitle_sprites_return
    GET r16,0x17
    inc r16
    rjmp .Ltitle_sprite_directory
.Ltitle_vs:
    ldi r18,0xd7
    SET 0x6f,r18
    ldi r18,0x3f
    SET 0x6e,r18
    ldi r18,0x50
    SET 0x6d,r18
    ldi r18,0x74
    SET 0x6c,r18
    movw r24,r14
    ldi r22,15
    call spy_gfx_service_8f37
.Ltitle_sprites_return:
    LEAVE
.Ltitle_font_read:
    ldi r22,lo8(0xd79e)
    ldi r23,hi8(0xd79e)
    add r22,r16
    adc r23,r1
    jmp spy_data_read
.Ltitle_sprite_text:
    call .Ltitle_font_read
    SET 0x0d,r24
    inc r16
    call .Ltitle_font_read
    SET 0x0e,r24
    inc r16
    call .Ltitle_font_read
    SET 0x10,r24
    inc r16
    call .Ltitle_font_read
.Ltitle_font_character:
    cpi r24,0x80
    breq .Ltitle_font_done
    SET 0x6e,r24
    GET r18,0x0d
    SET 0x6c,r18
    subi r18,lo8(-8)
    SET 0x0d,r18
    GET r18,0x0e
    SET 0x6d,r18
    GET r18,0x10
    SET 0x6f,r18
    inc r16
    call .Ltitle_font_read
    mov r12,r24                 /* source prefetches the next tile before service */
    movw r24,r14
    ldi r22,8
    call spy_gfx_service_8f37
    tst r24
    brne .Ltitle_font_return
    mov r24,r12
    rjmp .Ltitle_font_character
.Ltitle_font_done:
    clr r24
.Ltitle_font_return:
    ret

.section .text.spy_gfx_title_d654,"ax",@progbits
.global spy_gfx_title_d654
spy_gfx_title_d654:
    ENTER
    ldi r18,0x88
    SET 0,r18
    movw r24,r14
    call spy_gfx_title_background_d664
    tst r24
    brne .Ltitle_return
    movw r24,r14
    ldi r22,10
    call spy_gfx_service_8f37
    tst r24
    brne .Ltitle_return
    movw r24,r14
    call spy_gfx_title_sprites_d708
.Ltitle_return:
    LEAVE
