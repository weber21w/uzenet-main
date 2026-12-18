/* Two independently addressed foreground cache banks and native row raster.
 * The fixture owns SPI with interrupts disabled. It proves preparation and
 * pixels, not autonomous replenishment during an active video field.
 */
#include <avr/io.h>
#include <defines.h>
#include "../src/apu_inline.h"
.section .bss
.global band_lut,band_cache,band_meta,band_audio,band_guard
.global band_kind,band_index,band_bank,band_row,band_mask,band_status,band_length,sync_pulse
band_lut: .skip 1025
band_cache: .skip 1024
band_meta: .skip 96
band_audio: .skip 24
band_guard: .skip 16
band_kind: .skip 1
band_index: .skip 1
band_bank: .skip 1
band_row: .skip 1
band_mask: .skip 1
band_status: .skip 1
band_length: .skip 2
sync_pulse: .skip 1
.set spy_packed_audio,band_audio
.set spy_packed_palrow,band_palrow
.section .bss
.global band_palrow
band_palrow: .skip 16
.section .text.main,"ax",@progbits
.global main,band_ready,band_run,band_loaded,band_draw_ready,band_row_drawn,band_done
main:
    cli
    sbi _SFR_IO_ADDR(DDRB),SYNC_PIN
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
    sbi _SFR_IO_ADDR(PORTD),PD6
    sbi _SFR_IO_ADDR(PORTA),PA4
    sbi _SFR_IO_ADDR(DDRA),PA4
    sbi _SFR_IO_ADDR(DDRB),PB5
    sbi _SFR_IO_ADDR(DDRB),PB7
    ldi r24,255
    out _SFR_IO_ADDR(DDRC),r24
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
band_ready:
    nop
band_run:
    sbi _SFR_IO_ADDR(PORTA),PA4
    in r24,_SFR_IO_ADDR(SPSR)
    in r24,_SFR_IO_ADDR(SPDR)
    lds r18,band_kind
    tst r18
    brne .Lband_fixture_draw
    ldi r24,lo8(band_meta)
    ldi r25,hi8(band_meta)
    ldi r22,lo8(band_cache)
    ldi r23,hi8(band_cache)
    lds r18,band_bank
    tst r18
    breq .Lband_fixture_load
    subi r24,lo8(-48)
    sbci r25,hi8(-48)
    subi r22,lo8(-512)
    sbci r23,hi8(-512)
.Lband_fixture_load:
    lds r20,band_index
    call spy_direct_band
band_loaded:
    sts band_status,r24
    sts band_length,r22
    sts band_length+1,r23
    rjmp band_done
.Lband_fixture_draw:
    /* Native LUT conversion uses the original 32 source palette bytes. */
    ldi r24,lo8(band_lut)
    ldi r25,hi8(band_lut)
    lds r22,band_mask
    call spy_sparse_palette
    tst r24
    brne band_done
    /* Start background at source band*512 + row*64. */
.Lband_fixture_background:
    lds r23,band_index
    lsl r23
    lds r22,band_row
    ldi r24,64
    mul r22,r24
    mov r22,r0
    add r23,r1
    clr r1
    subi r23,lo8(-0x80)
    ldi r24,1
    call spy_sparse_prefetch_begin
    /* HSync accepts the selected metadata row, not a resident pixel row. */
    lds r24,band_row
    ldi r25,6
    mul r24,r25
    movw r24,r0
    clr r1
    subi r24,lo8(-(band_meta))
    sbci r25,hi8(-(band_meta))
    lds r18,band_bank
    tst r18
    breq band_draw_ready
    subi r24,lo8(-48)
    sbci r25,hi8(-48)
band_draw_ready:
    clr r2
    call spy_band_hsync
    call spy_band_prefix
    call spy_band_draw_line
    sbi _SFR_IO_ADDR(PORTA),PA4
band_row_drawn:
    lds r18,band_kind
    cpi r18,2
    brne band_done
    lds r18,band_row
    inc r18
    sts band_row,r18
    cpi r18,8
    brlo .Lband_fixture_background
band_done:
    rjmp band_run
#define VIDEO _SFR_IO_ADDR(PORTC)
#include "data/sparse/band-scanline.inc"
