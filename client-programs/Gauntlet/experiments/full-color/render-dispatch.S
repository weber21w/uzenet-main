/* VMODE entry for the kernel's register-saving ISR. The foreground publishes
 * only prepared pictures: disabled/busy -> blank, enabled=2 -> legacy text,
 * 8 lines -> HUD/status, 224 -> panorama, 192 -> pause (hud_valid bit7) or
 * world. Other heights fail closed. No new mode byte or static SRAM.
 * Every branch consumes 1024 cycles through the final IJMP. Frame entries
 * deduct that budget from their existing first-HSYNC padding.
 * SpeechRefill owns SPI only on an admitted world frame; blank/busy paths
 * must preserve a foreground transaction, and modal screens freeze speech.
 */
#include "raster-wait.h"
#include "../../audio/speech_buffer.h"
#if FC_DISPATCH_CYCLES != 1024
#error Full-color dispatch requires a 1024-cycle entry allowance
#endif
/* Replace each private padding loop with a counted jump to one shared loop.
 * Including setup, jump and shared IJMP this costs cycles+5, exactly like
 * the previous fc_wait + RJMP + MOVW/IJMP sequence. Even the short world
 * speech remainder uses the same 16-bit loop; no path touches SPI.
 */
.macro fc_dispatch_wait cycles
    .if (\cycles) < 5
    .error "Shared dispatch loop requires at least five padding cycles"
    .endif
    ldi r26,lo8(((\cycles)-1)/4)
    ldi r27,hi8(((\cycles)-1)/4)
    .rept ((\cycles)-1)%4/2
    rjmp .
    .endr
    .rept ((\cycles)-1)%2
    nop
    .endr
    rjmp .Ldispatch_delay
.endm
.section .text.FullColorRender,"ax",@progbits
.global FullColorRender
.type FullColorRender,@function
FullColorRender:
    lds r24,fc_enabled
    cpi r24,2
    breq .Ldispatch_text
    tst r24
    breq .Ldispatch_blank
    lds r24,fc_busy
    tst r24
    brne .Ldispatch_busy
    lds r24,fc_frames
    lds r25,fc_frames+1
    adiw r24,1
    sts fc_frames,r24
    sts fc_frames+1,r25
    lds r24,fc_render_lines
    cpi r24,8
    breq .Ldispatch_hud
    cpi r24,224
    breq .Ldispatch_front
    cpi r24,192
    brne .Ldispatch_unknown
    lds r24,hud_valid
    sbrc r24,7
    rjmp .Ldispatch_pause
    ldi r20,lo8(pm(fc_frame_entry))
    ldi r21,hi8(pm(fc_frame_entry))
    call fc_speech_refill
    fc_dispatch_wait FC_DISPATCH_CYCLES-34-(SPEECH_REFILL_CYCLES+4)-5
.Ldispatch_text:
    ldi r20,lo8(pm(FullColorTextFrame))
    ldi r21,hi8(pm(FullColorTextFrame))
    fc_dispatch_wait FC_DISPATCH_CYCLES-7-5
.Ldispatch_blank:
    fc_wait 20
    rjmp .Ldispatch_unknown
.Ldispatch_busy:
    lds r24,fc_missed
    inc r24
    sts fc_missed,r24
    fc_wait 11
    rjmp .Ldispatch_unknown
.Ldispatch_hud:
    ldi r20,lo8(pm(FullColorHudFrame))
    ldi r21,hi8(pm(FullColorHudFrame))
#if GAUNTLET_COLOR_WORDS
    call fc_speech_refill
    fc_dispatch_wait FC_DISPATCH_CYCLES-27-(SPEECH_REFILL_CYCLES+4)-5
#else
    fc_dispatch_wait FC_DISPATCH_CYCLES-27-5
#endif
.Ldispatch_front:
#if GAUNTLET_COLOR_WORDS
    ldi r20,lo8(pm(s240_render))
    ldi r21,hi8(pm(s240_render))
    call fc_speech_refill
    fc_dispatch_wait FC_DISPATCH_CYCLES-29-(SPEECH_REFILL_CYCLES+4)-5
#else
    ldi r20,lo8(pm(FullColorFrontFrame))
    ldi r21,hi8(pm(FullColorFrontFrame))
    fc_dispatch_wait FC_DISPATCH_CYCLES-29-5
#endif
.Ldispatch_unknown:
    ldi r20,lo8(pm(FullColorBlankFrame))
    ldi r21,hi8(pm(FullColorBlankFrame))
    fc_dispatch_wait FC_DISPATCH_CYCLES-31-5
.Ldispatch_pause:
#if GAUNTLET_COLOR_WORDS
    ldi r20,lo8(pm(s240_render))
    ldi r21,hi8(pm(s240_render))
    call fc_speech_refill
    fc_dispatch_wait FC_DISPATCH_CYCLES-35-(SPEECH_REFILL_CYCLES+4)-5
#else
    ldi r20,lo8(pm(FullColorPauseFrame))
    ldi r21,hi8(pm(FullColorPauseFrame))
    fc_dispatch_wait FC_DISPATCH_CYCLES-35-5
#endif
.Ldispatch_delay:
1:  sbiw r26,1
    brne 1b
    movw r30,r20
    ijmp
.size FullColorRender,.-FullColorRender
