/* Native v2 field -> view/LUT -> queue slots -> scanout.
 * Default: three preloaded rows. Receive variant: two preloaded rows, one armed
 * native packet. Pixel receive/publication feeds the third displayed row.
 * receive=2 enables a validated remaining-field prefix budget. Full-field palette
 * updates, sufficient receive capacity for every scene and game timing remain open. */
#include <avr/io.h>
#include "../src/sparse_config.h"
#include "../src/sparse_repeat_frame.h"
#include "../src/row_queue.h"
.section .bss
.global field_video_cache,field_video_frame,field_video_y,field_video_status
field_video_cache: .skip 96
field_video_frame: .skip 1
field_video_y: .skip 1
field_video_status: .skip 1
.global field_video_kind,field_video_phase
field_video_kind: .skip 1
field_video_phase: .skip 1
.global field_video_receive,field_video_partial,field_video_rotation
field_video_receive: .skip 1
field_video_partial: .skip 1
field_video_rotation: .skip 1
.section .text.main,"ax",@progbits
.global main,field_video_ready,field_video_run,field_video_armed,field_video_done
main:
    cli
    sts render_lines_count,r1
    sbi _SFR_IO_ADDR(PORTD),PD6
    sbi _SFR_IO_ADDR(PORTA),PA4
    sbi _SFR_IO_ADDR(DDRA),PA4
    sbi _SFR_IO_ADDR(DDRB),PB5
    sbi _SFR_IO_ADDR(DDRB),PB7
    ldi r24,(1<<SPE)|(1<<MSTR)
    out _SFR_IO_ADDR(SPCR),r24
    ldi r24,(1<<SPI2X)
    out _SFR_IO_ADDR(SPSR),r24
    cbi _SFR_IO_ADDR(PORTA),PA4
    ldi r24,1
    out _SFR_IO_ADDR(SPDR),r24
    .rept 16
    nop
    .endr
    ldi r24,0x40
    out _SFR_IO_ADDR(SPDR),r24
    .rept 16
    nop
    .endr
    sbi _SFR_IO_ADDR(PORTA),PA4
field_video_ready:
    nop
field_video_run:
    lds r18,field_video_kind
    cpi r18,1
    brne .Lqueue_fixture_not_audio
    ldi r24,lo8(spy_packed_audio)
    ldi r25,hi8(spy_packed_audio)
    call spy_inline_output
    clr r24
    rjmp .Lrepeat_field_done
.Lqueue_fixture_not_audio:
    cpi r18,2
    brne .Lqueue_fixture_prepare
    lds r30,field_video_phase
    call update_sound
    clr r24
    rjmp .Lrepeat_field_done
.Lqueue_fixture_prepare:
    lds r18,field_video_rotation
    cpi r18,3
    brsh .Lrepeat_field_argument
    lds r18,field_video_y
    cpi r18,238
    brsh .Lrepeat_field_argument
    andi r18,15
    cpi r18,14
    brlo .Lrepeat_field_load
.Lrepeat_field_argument:
    ldi r24,2
    rjmp .Lrepeat_field_done
.Lrepeat_field_load:
    ldi r24,lo8(field_video_cache)
    ldi r25,hi8(field_video_cache)
    lds r22,field_video_frame
    call spy_repeat_view_load
    tst r24
    SPARSE_FAR_NE .Lrepeat_field_done
    ldi r24,lo8(spy_pair_lut)
    ldi r25,hi8(spy_pair_lut)
    ldi r22,lo8(field_video_cache)
    ldi r23,hi8(field_video_cache)
    call spy_sparse_view_palette
    tst r24
    SPARSE_FAR_NE .Lrepeat_field_done
    ldi r22,lo8(SPY_REPEAT_FRAME0)
    ldi r23,hi8(SPY_REPEAT_FRAME0)
    lds r18,field_video_frame
    tst r18
    breq .Lrepeat_field_base
    ldi r22,lo8(SPY_REPEAT_FRAME1)
    ldi r23,hi8(SPY_REPEAT_FRAME1)
.Lrepeat_field_base:
    movw r6,r22
    subi r22,lo8(-64)
    sbci r23,hi8(-64)
    lds r18,field_video_y
    clr r19
    lsl r18
    rol r19
    add r22,r18
    adc r23,r19
    ldi r24,1
    call SpiRamReadU16
    movw r22,r24
    add r22,r6
    adc r23,r7
    subi r22,lo8(-(SPY_REPEAT_FRAME_PIXELS))
    sbci r23,hi8(-(SPY_REPEAT_FRAME_PIXELS))
    /* Queue init preserves the pending external address in r6:r7 only if we
     * save it explicitly: the address just computed here is the row payload. */
    movw r6,r22
    ldi r24,lo8(spy_row_queue_state)
    ldi r25,hi8(spy_row_queue_state)
    ldi r22,lo8(spy_packed_rows)
    ldi r23,hi8(spy_packed_rows)
    call spy_row_queue_init
    sts spy_queue_stream_left,r1
    /* Rotate an empty ring to exercise every physical write/commit slot.
     * All subsequent packet lengths, bytes and ownership come from native APIs. */
    lds r18,field_video_rotation
    sts spy_row_queue_state+SPY_ROW_QUEUE_HEAD,r18
    sts spy_row_queue_state+SPY_ROW_QUEUE_TAIL,r18
    movw r22,r6
    ldi r24,1
    call spy_sparse_prefetch_begin
    ldi r18,3
    lds r19,field_video_receive
    tst r19
    breq .Lqueue_fixture_count
    ldi r18,2
.Lqueue_fixture_count:
    mov r5,r18
.Lqueue_fixture_packet:
    ldi r24,lo8(spy_row_queue_state)
    ldi r25,hi8(spy_row_queue_state)
    call spy_row_queue_begin
    tst r24
    SPARSE_FAR_NE .Lrepeat_field_done
    ldi r24,lo8(spy_row_queue_state)
    ldi r25,hi8(spy_row_queue_state)
    ldi r22,128
    call spy_row_queue_fill
    tst r24
    SPARSE_FAR_NE .Lrepeat_field_done
    ldi r24,lo8(spy_row_queue_state)
    ldi r25,hi8(spy_row_queue_state)
    call spy_row_queue_publish
    tst r24
    SPARSE_FAR_NE .Lrepeat_field_done
    dec r5
    brne .Lqueue_fixture_packet
    ldi r24,lo8(spy_row_queue_state)
    ldi r25,hi8(spy_row_queue_state)
    call spy_row_queue_take
    tst r24
    SPARSE_FAR_NE .Lrepeat_field_done
    lds r18,field_video_receive
    tst r18
    breq .Lqueue_fixture_deselect
    ldi r24,lo8(spy_row_queue_state)
    ldi r25,hi8(spy_row_queue_state)
    call spy_row_queue_begin
    tst r24
    SPARSE_FAR_NE .Lrepeat_field_done
    lds r22,field_video_partial
    tst r22
    breq .Lqueue_fixture_palettes
    ldi r24,lo8(spy_row_queue_state)
    ldi r25,hi8(spy_row_queue_state)
    call spy_row_queue_fill
    tst r24
    SPARSE_FAR_NE .Lrepeat_field_done
    rjmp .Lqueue_fixture_palettes
.Lqueue_fixture_deselect:
    sbi _SFR_IO_ADDR(PORTA),PA4
.Lqueue_fixture_palettes:
    lds r18,field_video_receive
    cpi r18,2
    brne .Lqueue_fixture_palette_source
    ldi r18,237
    lds r19,field_video_y
    sub r18,r19
    sts spy_queue_stream_left,r18
.Lqueue_fixture_palette_source:
    lds r18,field_video_y
    lsr r18
    lsr r18
    andi r18,60
    ldi r26,lo8(field_video_cache)
    ldi r27,hi8(field_video_cache)
    add r26,r18
    adc r27,r1
    ldi r30,lo8(spy_pair_palpacked)
    ldi r31,hi8(spy_pair_palpacked)
    ldi r18,4
.Lrepeat_field_palettes:
    ld r19,X+
    st Z+,r19
    dec r18
    brne .Lrepeat_field_palettes
    call spy_pair_video_prime
    sts field_video_status,r1
    /* Preparation ran with CLI for SPI timing. Let blank kernel fields restore
     * physical sync phase before publishing the first acquired display row. */
    sei
    ldi r24,2
    clr r25
    call WaitVsync
field_video_armed:
    ldi r24,240
    sts render_lines_count,r24
    sei
.Lrepeat_field_wait:
    ldi r24,1
    clr r25
    call WaitVsync
    rjmp .Lrepeat_field_wait
.Lrepeat_field_done:
    sts field_video_status,r24
field_video_done:
    rjmp field_video_run
