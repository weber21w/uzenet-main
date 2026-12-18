/* Actual SPI expansion followed by the common pixel path, two repeated rows. */
#include <avr/io.h>
.section .bss
.global pair_video_mask,pair_video_status,pair_video_lengths,pair_video_bank,pair_video_address
pair_video_mask: .skip 1
pair_video_status: .skip 1
pair_video_lengths: .skip 2
pair_video_bank: .skip 1
pair_video_address: .skip 2
.section .text.main,"ax",@progbits
.global main,pair_video_ready,pair_video_expanded,pair_video_armed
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
pair_video_ready:
    ldi r24,lo8(spy_pair_lut)
    ldi r25,hi8(spy_pair_lut)
    lds r22,pair_video_mask
    call spy_sparse_palette
    sts pair_video_status,r24
    lds r24,pair_video_bank
    lds r22,pair_video_address
    lds r23,pair_video_address+1
    call spy_sparse_prefetch_begin
    ldi r24,lo8(spy_pair_row0)
    ldi r25,hi8(spy_pair_row0)
    call spy_sparse_pairs_read
    sts pair_video_lengths,r22
    ldi r24,lo8(spy_pair_row1)
    ldi r25,hi8(spy_pair_row1)
    call spy_sparse_pairs_read
    sts pair_video_lengths+1,r22
pair_video_expanded:
    call spy_pair_video_prime
pair_video_armed:
    ldi r24,240
    sts render_lines_count,r24
    sei
.Lpair_video_wait:
    ldi r24,1
    clr r25
    call WaitVsync
    rjmp .Lpair_video_wait
