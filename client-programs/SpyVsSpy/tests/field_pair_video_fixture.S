/* Published native SPRS field -> cached metadata/palette -> two pixel rows. */
#include <avr/io.h>
#include "../src/sparse_config.h"
#include "../src/sparse_frame.h"
#include "../src/sparse_schedule.h"
.section .bss
.global field_video_cache,field_video_kind,field_video_frame,field_video_y,field_video_status,field_video_lengths
field_video_cache: .skip SPY_SCHEDULE_BYTES
field_video_kind: .skip 1 /* 1=pure cached-palette test, 0=field to video */
field_video_frame: .skip 1
field_video_y: .skip 1
field_video_status: .skip 1
field_video_lengths: .skip 2
.section .text.main,"ax",@progbits
.global main,field_video_ready,field_video_run,field_video_palette_done,field_video_expanded,field_video_armed,field_video_done
main:
    cli
    sts render_lines_count,r1
    sbi _SFR_IO_ADDR(PORTD),PD6
    sbi _SFR_IO_ADDR(PORTA),PA4
    sbi _SFR_IO_ADDR(DDRA),PA4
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
    tst r18
    brne .Lfield_palette
    ldi r24,lo8(field_video_cache)
    ldi r25,hi8(field_video_cache)
    lds r22,field_video_frame
    call spy_sparse_schedule_load
    tst r24
    SPARSE_FAR_NE .Lfield_done
.Lfield_palette:
    ldi r24,lo8(spy_pair_lut)
    ldi r25,hi8(spy_pair_lut)
    ldi r22,lo8(field_video_cache)
    ldi r23,hi8(field_video_cache)
    call spy_sparse_palette_cache
field_video_palette_done:
    tst r24
    SPARSE_FAR_NE .Lfield_done
    lds r18,field_video_kind
    tst r18
    SPARSE_FAR_NE .Lfield_done
    ldi r22,lo8(SPY_SPARSE_FRAME0)
    ldi r23,hi8(SPY_SPARSE_FRAME0)
    lds r18,field_video_frame
    tst r18
    breq .Lfield_base
    ldi r22,lo8(SPY_SPARSE_FRAME1)
    ldi r23,hi8(SPY_SPARSE_FRAME1)
.Lfield_base:
    movw r6,r22
    lds r16,field_video_y
    clr r17
.Lfield_row:
    /* The preceding row decoder leaves a sequential read selected. Random
     * offset-table reads require a fresh command boundary. */
    sbi _SFR_IO_ADDR(PORTA),PA4
    movw r22,r6
    subi r22,lo8(-64)
    sbci r23,hi8(-64)
    mov r18,r16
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
    subi r22,lo8(-(SPY_SPARSE_FRAME_PIXELS))
    sbci r23,hi8(-(SPY_SPARSE_FRAME_PIXELS))
    ldi r24,1
    call spy_sparse_prefetch_begin
    ldi r24,lo8(spy_pair_row0)
    ldi r25,hi8(spy_pair_row0)
    tst r17
    breq .Lfield_decode
    ldi r24,lo8(spy_pair_row1)
    ldi r25,hi8(spy_pair_row1)
.Lfield_decode:
    call spy_sparse_pairs_read
    ldi r26,lo8(field_video_lengths)
    ldi r27,hi8(field_video_lengths)
    add r26,r17
    adc r27,r1
    st X,r22
    ldi r24,lo8(field_video_cache)
    ldi r25,hi8(field_video_cache)
    mov r22,r16
    call spy_sparse_schedule_length
    tst r24
    SPARSE_FAR_NE .Lfield_done
    ldi r26,lo8(field_video_lengths)
    ldi r27,hi8(field_video_lengths)
    add r26,r17
    adc r27,r1
    ld r18,X
    cp r22,r18
    brne .Lfield_bad_length
    inc r16
    inc r17
    cpi r17,2
    brne .Lfield_row
    lds r18,field_video_y
    lsr r18
    lsr r18
    andi r18,60
    ldi r26,lo8(field_video_cache+SPY_SCHEDULE_PALETTES)
    ldi r27,hi8(field_video_cache+SPY_SCHEDULE_PALETTES)
    add r26,r18
    adc r27,r1
    ldi r30,lo8(spy_pair_palpacked)
    ldi r31,hi8(spy_pair_palpacked)
    ldi r18,4
.Lfield_palrow:
    ld r19,X+
    st Z+,r19
    dec r18
    brne .Lfield_palrow
field_video_expanded:
    call spy_pair_video_prime
    sts field_video_status,r1
field_video_armed:
    ldi r24,240
    sts render_lines_count,r24
    sei
.Lfield_wait:
    ldi r24,1
    clr r25
    call WaitVsync
    rjmp .Lfield_wait
.Lfield_bad_length:
    ldi r24,3
.Lfield_done:
    sts field_video_status,r24
field_video_done:
    rjmp field_video_run
