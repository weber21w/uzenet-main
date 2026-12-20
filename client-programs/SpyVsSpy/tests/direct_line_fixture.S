/* Isolated direct SPI BG / native-composed SRAM FG line. No field deadlines. */
#include <avr/io.h>
#include <defines.h>
#include "../src/apu_inline.h"
#define VIDEO _SFR_IO_ADDR(DATA_PORT)
.section .bss
.global direct_lut,direct_workspace,spy_direct_mask,spy_packed_palrow,spy_packed_audio
direct_lut: .skip 1025
direct_workspace: .skip 278
.set spy_direct_mask,direct_workspace+128
spy_packed_palrow: .skip 16
spy_packed_audio: .skip 24
.global sync_pulse,direct_length,direct_ppumask,direct_status,direct_spi_status
sync_pulse: .skip 1
direct_length: .skip 1
direct_ppumask: .skip 1
direct_status: .skip 1
direct_spi_status: .skip 1
.section .text.main,"ax",@progbits
.global main,direct_ready,direct_run,direct_armed,direct_done
main:
    cli
    ldi r24,255
    out _SFR_IO_ADDR(DDRC),r24
    sbi _SFR_IO_ADDR(DDRB),SYNC_PIN
    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN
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
direct_ready:
    nop
direct_run:
    sbi _SFR_IO_ADDR(PORTA),PA4
    in r18,_SFR_IO_ADDR(SPSR)
    in r18,_SFR_IO_ADDR(SPDR)
    ldi r24,lo8(direct_workspace)
    ldi r25,hi8(direct_workspace)
    lds r22,direct_length
    call spy_direct_split
    tst r24
    brne .Ldirect_fixture_done
    ldi r24,lo8(direct_lut)
    ldi r25,hi8(direct_lut)
    lds r22,direct_ppumask
    call spy_sparse_palette
    tst r24
    brne .Ldirect_fixture_done
    ldi r26,lo8(direct_workspace+256)
    ldi r27,hi8(direct_workspace+256)
    ldi r30,lo8(spy_packed_palrow)
    ldi r31,hi8(spy_packed_palrow)
    ldi r20,16
    ldi r19,hi8(direct_lut)
.Ldirect_fixture_palettes:
    ld r18,X+
    add r18,r19
    st Z+,r18
    dec r20
    brne .Ldirect_fixture_palettes
    ldi r24,1
    ldi r22,0
    ldi r23,0xe0
    ldi r20,lo8(direct_workspace+192)
    ldi r21,hi8(direct_workspace+192)
    ldi r18,64
    clr r19
    call SpiRamWriteFrom
    ldi r24,1
    ldi r22,0
    ldi r23,0xe0
    call spy_sparse_prefetch_begin
direct_armed:
    clr r2
    ldi r24,lo8(direct_workspace)
    ldi r25,hi8(direct_workspace)
    call spy_direct_hsync
    call spy_direct_prefix
    call spy_direct_draw_line
    in r18,_SFR_IO_ADDR(SPSR)
    sts direct_spi_status,r18
    clr r24
.Ldirect_fixture_done:
    sts direct_status,r24
direct_done:
    rjmp direct_run
#include "../data/sparse/direct-scanline.inc"
