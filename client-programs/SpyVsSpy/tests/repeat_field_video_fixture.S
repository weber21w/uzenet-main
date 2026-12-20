/* Native v2 field -> validated view -> LUT/packets -> prepared-row raster.
 * Two adjacent even/odd source rows repeat after preparation. No active SPI
 * streaming or source/game timing is implemented by this diagnostic fixture. */
#include <avr/io.h>
#include "../src/sparse_config.h"
#include "../src/sparse_repeat_frame.h"
.section .bss
.global field_video_cache,field_video_frame,field_video_y,field_video_status
field_video_cache: .skip 96
field_video_frame: .skip 1
field_video_y: .skip 1
field_video_status: .skip 1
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
    lds r18,field_video_y
    cpi r18,239
    brsh .Lrepeat_field_argument
    sbrs r18,0
    rjmp .Lrepeat_field_load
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
    ldi r24,1
    call spy_sparse_prefetch_begin
    ldi r24,lo8(spy_pair_row0)
    ldi r25,hi8(spy_pair_row0)
    call spy_repeat_packet_read
    tst r24
    SPARSE_FAR_NE .Lrepeat_field_done
    sts spy_packed_lengths,r22
    ldi r24,lo8(spy_pair_row1)
    ldi r25,hi8(spy_pair_row1)
    call spy_repeat_packet_read
    tst r24
    SPARSE_FAR_NE .Lrepeat_field_done
    sts spy_packed_lengths+1,r22
    sbi _SFR_IO_ADDR(PORTA),PA4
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
