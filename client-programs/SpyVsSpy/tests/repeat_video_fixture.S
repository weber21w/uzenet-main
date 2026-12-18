/* Host installs actual native packets and palette metadata between lines.
 * This fixture qualifies decoding/beam timing, not an active SPI producer. */
#include <avr/io.h>
.section .bss
.global field_video_cache,field_video_kind,field_video_frame,field_video_status
field_video_cache: .skip 96
field_video_kind: .skip 1
field_video_frame: .skip 1
field_video_status: .skip 1
.section .text.main,"ax",@progbits
.global main,field_video_ready,field_video_run,field_video_done,field_video_armed
main:
    cli
    sts render_lines_count,r1
    ldi r24,lo8(spy_packed_audio)
    ldi r25,hi8(spy_packed_audio)
    call spy_inline_reset
field_video_ready:
    nop
field_video_run:
    lds r18,field_video_kind
    cpi r18,1
    breq .Lrepeat_fixture_palette
    cpi r18,2
    breq .Lrepeat_fixture_reference
    cpi r18,3
    breq .Lrepeat_fixture_kernel
    call spy_pair_video_prime
field_video_armed:
    ldi r24,240
    sts render_lines_count,r24
    sei
.Lrepeat_fixture_wait:
    ldi r24,1
    clr r25
    call WaitVsync
    rjmp .Lrepeat_fixture_wait
.Lrepeat_fixture_palette:
    ldi r24,lo8(spy_pair_lut)
    ldi r25,hi8(spy_pair_lut)
    ldi r22,lo8(field_video_cache)
    ldi r23,hi8(field_video_cache)
    call spy_sparse_view_palette
    rjmp .Lrepeat_fixture_done
.Lrepeat_fixture_reference:
    ldi r24,lo8(spy_packed_audio)
    ldi r25,hi8(spy_packed_audio)
    call spy_inline_output
    rjmp .Lrepeat_fixture_done
.Lrepeat_fixture_kernel:
    lds r30,field_video_frame
    call update_sound
    clr r24
.Lrepeat_fixture_done:
    sts field_video_status,r24
field_video_done:
    rjmp field_video_run
