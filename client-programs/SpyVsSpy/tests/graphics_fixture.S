/* Native graphics production code. Only the source work/input boundary is
 * supplied here: each requested wait applies one video tick, and pad samples
 * come from explicit logical inputs. This is not a source-time scheduler. */
#include <avr/io.h>
.global spy_oam,spy_line_admission,spy_sd_context,spy_sd_buffer
.set spy_oam,0xd1c
.set spy_line_admission,0xe34
.set spy_sd_context,spy_line_admission
.set spy_sd_buffer,0x100
.section .bss
.global gfx_kind,gfx_selector,gfx_status,gfx_pad1,gfx_pad2,gfx_expansion
.global gfx_waits,gfx_samples
gfx_kind: .skip 1
gfx_selector: .skip 1
gfx_status: .skip 1
gfx_pad1: .skip 1
gfx_pad2: .skip 1
gfx_expansion: .skip 1
gfx_waits: .skip 2
gfx_samples: .skip 2
.global gfx_delays
gfx_delays: .skip 7             /* u16 short count, u16 long count, u24 cycles */
.section .progmem.graphics_fixture,"a",@progbits
gfx_filename: .ascii "FIXTURE UZE"
gfx_palette_functions:
    .word pm(spy_palette_select_c539),pm(spy_palette_bg_c56e),pm(spy_palette_sprites_c57e)
    .word pm(spy_palette_submit_c58e),pm(spy_palette_clamp_fe9e),pm(spy_palette_darken_fe6e)
    .word pm(spy_palette_save_fef8),pm(spy_palette_brighten_ff19),pm(spy_palette_restore_ff3c)
    .word pm(spy_palette_fade_out_fe44),pm(spy_palette_fade_in_febe),pm(spy_palette_clear_8f87)
    .word pm(spy_scene_clear_8542)
.section .text.main,"ax",@progbits
.global main,gfx_ready,gfx_run,gfx_returned,gfx_done,gfx_failed
main:
    cli
    ldi r24,lo8(gfx_filename)
    ldi r25,hi8(gfx_filename)
    call spy_storage_start
    tst r24
    breq .Lstorage_ready
    rjmp gfx_failed
.Lstorage_ready:
gfx_ready:
gfx_run:
    sts gfx_waits,r1
    sts gfx_waits+1,r1
    sts gfx_samples,r1
    sts gfx_samples+1,r1
    ldi r26,lo8(gfx_delays)
    ldi r27,hi8(gfx_delays)
    ldi r18,7
.Lclear_delay_counters:
    st X+,r1
    dec r18
    brne .Lclear_delay_counters
    call spy_state_load
    ldi r24,lo8(spy_oam)
    ldi r25,hi8(spy_oam)
    lds r18,gfx_kind
    cpi r18,19
    brlo .Lold_kinds
    subi r18,19
    lsl r18
    ldi r30,lo8(gfx_palette_functions)
    ldi r31,hi8(gfx_palette_functions)
    add r30,r18
    adc r31,r1
    lpm r18,Z+
    lpm r31,Z
    mov r30,r18
    lds r22,gfx_selector
    icall
    rjmp gfx_returned
.Lold_kinds:
    cpi r18,1
    brne .Lnot_attribute
    call spy_gfx_attribute_900e
    rjmp gfx_returned
.Lnot_attribute:
    cpi r18,2
    brne .Lnot_address
    call spy_gfx_address_9111
    rjmp gfx_returned
.Lnot_address:
    cpi r18,3
    brne .Lnot_submit
    call spy_gfx_submit_90cb
    rjmp gfx_returned
.Lnot_submit:
    cpi r18,4
    brne .Lnot_text
    call spy_gfx_text_9130
    rjmp gfx_returned
.Lnot_text:
    cpi r18,5
    brne .Lnot_rectangle
    call spy_gfx_rectangle_91bc
    rjmp gfx_returned
.Lnot_rectangle:
    cpi r18,6
    brne .Lnot_hud
    call spy_gfx_hud_8407
    rjmp gfx_returned
.Lnot_hud:
    cpi r18,7
    brne .Lnot_clock
    call spy_clock_8341
    tst r24
    brne .Lclock_hud
    rjmp gfx_returned
.Lclock_hud:
    ldi r24,lo8(spy_oam)
    ldi r25,hi8(spy_oam)
    call spy_gfx_hud_8407
    rjmp gfx_returned
.Lnot_clock:
    cpi r18,8
    brne .Lnot_title_bg
    call spy_gfx_title_background_d664
    rjmp gfx_returned
.Lnot_title_bg:
    cpi r18,9
    brne .Lnot_title_sprites
    call spy_gfx_title_sprites_d708
    rjmp gfx_returned
.Lnot_title_sprites:
    cpi r18,10
    brne .Lnot_title
    call spy_gfx_title_d654
    rjmp gfx_returned
.Lnot_title:
    cpi r18,12
    brne .Lnot_draw_command
    call spy_source_draw_8a19
    rjmp gfx_returned
.Lnot_draw_command:
    cpi r18,13
    brne .Lnot_held
    call spy_source_held_8b98
    rjmp gfx_returned
.Lnot_held:
    cpi r18,14
    brne .Lnot_player1
    call spy_source_player_9b82
    rjmp gfx_returned
.Lnot_player1:
    cpi r18,15
    brne .Lnot_player2
    call spy_source_player_9b9b
    rjmp gfx_returned
.Lnot_player2:
    cpi r18,16
    brne .Lnot_project
    call spy_source_project_9bb4
    rjmp gfx_returned
.Lnot_project:
    cpi r18,17
    brne .Lnot_map
    call spy_source_map_dbeb
    rjmp gfx_returned
.Lnot_map:
    cpi r18,18
    brne .Lnot_sprites
    call spy_source_sprites_9b55
    rjmp gfx_returned
.Lnot_sprites:
    cpi r18,11
    brne .Lservice
    call spy_gfx_title_d654
    tst r24
    brne gfx_returned
    ldi r24,lo8(spy_oam)
    ldi r25,hi8(spy_oam)
    ldi r22,2
    call spy_gfx_service_8f37
    ldi r24,lo8(spy_oam)
    ldi r25,hi8(spy_oam)
    ldi r22,7
    call spy_gfx_service_8f37
    ldi r24,lo8(spy_oam)
    mov r14,r24
    ldi r24,hi8(spy_oam)
    mov r15,r24
.Ltitle_drain:
    lds r18,spy_oam+7
    tst r18
    breq gfx_returned
    ldi r24,1
    call spy_gfx_wait
    rjmp .Ltitle_drain
.Lservice:
    lds r22,gfx_selector
    call spy_gfx_service_8f37
gfx_returned:
    sts gfx_status,r24
    call spy_state_commit
gfx_done:
    rjmp gfx_run
gfx_failed:
    ldi r24,255
    sts gfx_status,r24
    rjmp gfx_failed

.section .text.spy_gfx_wait,"ax",@progbits
.global spy_gfx_wait
spy_gfx_wait:
    lds r24,gfx_waits
    lds r25,gfx_waits+1
    adiw r24,1
    sts gfx_waits,r24
    sts gfx_waits+1,r25
    call spy_state_commit
    movw r24,r14
    call spy_ppu_tick_930c
    clr r24
    ret
.section .text.spy_gfx_sample,"ax",@progbits
.global spy_gfx_sample
spy_gfx_sample:
    lds r24,gfx_samples
    lds r25,gfx_samples+1
    adiw r24,1
    sts gfx_samples,r24
    sts gfx_samples+1,r25
    lds r24,gfx_pad1
    lds r22,gfx_pad2
    lds r20,gfx_expansion
    or r22,r20
    ret

.section .text.spy_palette_delay,"ax",@progbits
.global spy_palette_delay
spy_palette_delay:
    cpi r20,1
    breq .Lshort_delay
    cpi r20,2
    brne .Lbad_delay
    cpi r24,lo8(115329)
    brne .Lbad_delay
    cpi r25,hi8(115329)
    brne .Lbad_delay
    cpi r22,hh8(115329)
    brne .Lbad_delay
    ldi r26,lo8(gfx_delays+2)
    ldi r27,hi8(gfx_delays+2)
    rjmp .Lcount_delay
.Lshort_delay:
    cpi r24,lo8(1793)
    brne .Lbad_delay
    cpi r25,hi8(1793)
    brne .Lbad_delay
    tst r22
    brne .Lbad_delay
    ldi r26,lo8(gfx_delays)
    ldi r27,hi8(gfx_delays)
.Lcount_delay:
    ld r18,X+
    ld r19,X
    subi r18,lo8(-1)
    sbci r19,hi8(-1)
    st X,r19
    st -X,r18
    lds r18,gfx_delays+4
    lds r19,gfx_delays+5
    lds r20,gfx_delays+6
    add r18,r24
    adc r19,r25
    adc r20,r22
    sts gfx_delays+4,r18
    sts gfx_delays+5,r19
    sts gfx_delays+6,r20
    jmp spy_gfx_wait
.Lbad_delay:
    ldi r24,4
    ret
